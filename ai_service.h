#ifndef AI_SERVICE_H
#define AI_SERVICE_H

#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <driver/i2s_tdm.h>
#include <FS.h>
#include <SD.h>
#include "storage.h"
#include "config.h"
#include "es7210_driver.h"

// =============================================================================
// AI Service Configuration
// =============================================================================

#define OPENAI_WHISPER_URL "https://api.openai.com/v1/audio/transcriptions"
#define OPENAI_CHAT_URL "https://api.openai.com/v1/chat/completions"
#define OPENAI_TTS_URL "https://api.openai.com/v1/audio/speech"
#define CLAUDE_URL "https://api.anthropic.com/v1/messages"

// Audio recording settings - OPTIMIZED FOR WHISPER!
#define RECORD_SAMPLE_RATE 16000  // 16kHz = Whisper's native rate (3x faster!)
#define RECORD_BITS 16
#define RECORD_CHANNELS 4  // ES7210 has 4 channels in TDM mode
#define RECORD_BUFFER_SIZE 4096
#define MAX_RECORD_TIME_MS 5000   // 5 seconds = ~160KB file (fast upload)

// Why 16kHz? Whisper internally resamples to 16kHz anyway!
// 48kHz → 16kHz = 3x smaller files, 3x faster upload, faster processing

// File paths
#define AUDIO_TEMP_FILE "/temp_audio.wav"
#define AUDIO_RESPONSE_FILE "/temp_response.pcm"  // PCM = no decode needed!
#define HISTORY_FILE "/ai_history.json"

// =============================================================================
// WAV Header Structure
// =============================================================================

struct WAVHeader {
    char riff[4] = {'R', 'I', 'F', 'F'};
    uint32_t fileSize;
    char wave[4] = {'W', 'A', 'V', 'E'};
    char fmt[4] = {'f', 'm', 't', ' '};
    uint32_t fmtSize = 16;
    uint16_t audioFormat = 1;  // PCM
    uint16_t numChannels;
    uint32_t sampleRate;
    uint32_t byteRate;
    uint16_t blockAlign;
    uint16_t bitsPerSample = RECORD_BITS;
    char data[4] = {'d', 'a', 't', 'a'};
    uint32_t dataSize;
} __attribute__((packed));

// =============================================================================
// AIService Class
// =============================================================================

class AIService {
private:
    struct ConversationEntry {
        String user;
        String assistant;
    };

    bool recording;
    unsigned long recordStartTime;
    File audioFile;
    size_t recordedBytes;
    std::vector<ConversationEntry> history;
    i2s_chan_handle_t i2s_rx_chan;
    bool initialized;
    ES7210 es7210;
    bool is_recording = false;
    bool adc_initialized = false;

    bool transcribeAudio(String& result) {
        String apiKey = storage.getOpenAIKey();
        if (apiKey.length() == 0) {
            result = "OpenAI API key not configured";
            return false;
        }

        File file = SD.open(AUDIO_TEMP_FILE, FILE_READ);
        if (!file) {
            Serial.println("[AI] Failed to open audio file for upload");
            return false;
        }

        size_t fileSize = file.size();
        Serial.printf("[AI] Uploading %d bytes to Whisper API...\n", fileSize);

        WiFiClientSecure client;
        client.setInsecure();
        client.setTimeout(30000);  // 30 second timeout
        
        Serial.println("[AI] Connecting to api.openai.com...");
        if (!client.connect("api.openai.com", 443)) {
            Serial.println("[AI] ⚠️  Connection to OpenAI failed");
            Serial.printf("[AI] WiFi status: %d\n", WiFi.status());
            file.close();
            return false;
        }
        Serial.println("[AI] ✓ Connected to OpenAI");

        String boundary = "----WebKitFormBoundary7MA4YWxkTrZu0gW";
        
        // Build the multipart body
        String header = "--" + boundary + "\r\n";
        header += "Content-Disposition: form-data; name=\"file\"; filename=\"audio.wav\"\r\n";
        header += "Content-Type: audio/wav\r\n\r\n";
        
        String footer = "\r\n--" + boundary + "\r\n";
        footer += "Content-Disposition: form-data; name=\"model\"\r\n\r\n";
        footer += "whisper-1\r\n";
        footer += "--" + boundary + "\r\n";
        footer += "Content-Disposition: form-data; name=\"language\"\r\n\r\n";
        footer += "de\r\n";  // Restrict to German (will also understand English)
        footer += "--" + boundary + "\r\n";
        footer += "Content-Disposition: form-data; name=\"temperature\"\r\n\r\n";
        footer += "0\r\n";  // Deterministic = faster decoding
        footer += "--" + boundary + "\r\n";
        footer += "Content-Disposition: form-data; name=\"response_format\"\r\n\r\n";
        footer += "json\r\n";  // More efficient parsing
        footer += "--" + boundary + "--\r\n";

        size_t contentLength = header.length() + fileSize + footer.length();

        // Send HTTP request
        Serial.println("[AI] Sending HTTP headers...");
        client.print("POST /v1/audio/transcriptions HTTP/1.1\r\n");
        client.print("Host: api.openai.com\r\n");
        client.print("Authorization: Bearer " + apiKey + "\r\n");
        client.print("Content-Type: multipart/form-data; boundary=" + boundary + "\r\n");
        client.print("Content-Length: " + String(contentLength) + "\r\n");
        client.print("Connection: close\r\n\r\n");

        // Send header
        client.print(header);

        // Send file data in chunks with progress
        Serial.println("[AI] Uploading audio data...");
        uint8_t buffer[2048];  // Larger buffer = fewer TLS writes = faster upload
        size_t bytesSent = 0;
        size_t lastProgress = 0;
        
        while (file.available()) {
            size_t bytesRead = file.read(buffer, sizeof(buffer));
            client.write(buffer, bytesRead);
            bytesSent += bytesRead;
            
            // Show progress every 20%
            size_t progress = (bytesSent * 100) / fileSize;
            if (progress >= lastProgress + 20) {
                Serial.printf("[AI] Upload: %d%%\n", progress);
                
                // Update UI status (no lv_timer_handler - slows down TLS!)
                extern void ui_aibot_set_status(const char* text);
                char statusMsg[32];
                snprintf(statusMsg, sizeof(statusMsg), "Uploading %d%%", progress);
                ui_aibot_set_status(statusMsg);
                
                lastProgress = progress;
            }
        }
        file.close();
        Serial.println("[AI] Upload complete, sending request footer...");
        
        // Update UI - upload done, now processing
        extern void ui_aibot_set_status(const char* text);
        ui_aibot_set_status("Processing...");

        // Send footer
        client.print(footer);

        // Wait for response - don't wait for available(), wait for connected()!
        Serial.println("[AI] Waiting for Whisper response...");
        unsigned long start = millis();
        unsigned long lastUi = 0;
        
        while (client.connected() && !client.available()) {
            if (millis() - start > 15000) {   // 15s reicht bei 160kB locker
                Serial.println("[AI] ⚠️  Whisper timeout");
                client.stop();
                return false;
            }
            
            // UI update throttled to 300ms (don't slow down TLS!)
            if (millis() - lastUi > 300) {
                lv_timer_handler();
                lastUi = millis();
            }
            
            delay(10);
        }

        if (!client.available()) {
            Serial.println("[AI] ⚠️  Response timeout");
            client.stop();
            return false;
        }
        
        Serial.println("[AI] Reading response...");

        // Skip HTTP headers
        while (client.available()) {
            String line = client.readStringUntil('\n');
            if (line == "\r") break;
        }

        // Read JSON response incrementally (much faster than readString()!)
        String response;
        response.reserve(512);  // Pre-allocate for efficiency
        unsigned long lastData = millis();
        
        while (client.connected()) {
            while (client.available()) {
                char c = client.read();
                response += c;
                lastData = millis();
            }
            if (millis() - lastData > 1000) break; // 1s ohne neue Daten → fertig
            delay(1);
        }
        client.stop();

        if (response.length() > 0) {
            DynamicJsonDocument doc(2048);
            DeserializationError error = deserializeJson(doc, response);
            
            if (!error && doc.containsKey("text")) {
                result = doc["text"].as<String>();
                Serial.printf("[AI] ✓ Transcription: %s\n", result.c_str());
                return true;
            } else if (doc.containsKey("error")) {
                Serial.printf("[AI] Whisper error: %s\n", doc["error"]["message"].as<String>().c_str());
                return false;
            }
        }

        Serial.println("[AI] Whisper API failed");
        return false;
    }

    bool getOpenAIResponse(const String& userMessage, String& response) {
        String apiKey = storage.getOpenAIKey();
        if (apiKey.length() == 0) {
            Serial.println("[AI] ⚠️  OpenAI API key not configured");
            response = "OpenAI API key not configured";
            return false;
        }

        WiFiClientSecure client;
        client.setInsecure();
        HTTPClient https;

        // Smaller buffer to prevent crashes
        DynamicJsonDocument doc(2048);
        doc["model"] = "gpt-4o-mini";
        doc["max_tokens"] = 30;  // Short responses = faster generation + smaller TTS
        doc["temperature"] = 0.4;  // Lower temp = faster, more focused responses
        
        JsonArray messages = doc.createNestedArray("messages");
        
        // Only keep last 2 conversation pairs to save memory
        int startIdx = max(0, (int)history.size() - 2);
        for (int i = startIdx; i < history.size(); i++) {
            JsonObject userMsg = messages.createNestedObject();
            userMsg["role"] = "user";
            userMsg["content"] = history[i].user;
            
            JsonObject assistantMsg = messages.createNestedObject();
            assistantMsg["role"] = "assistant";
            assistantMsg["content"] = history[i].assistant;
        }
        
        // Add current message
        JsonObject currentMsg = messages.createNestedObject();
        currentMsg["role"] = "user";
        currentMsg["content"] = userMessage;

        String jsonStr;
        serializeJson(doc, jsonStr);
        if (!https.begin(client, OPENAI_CHAT_URL)) {
            Serial.println("[AI] ⚠️  HTTPS begin failed");
            return false;
        }
        
        https.addHeader("Authorization", "Bearer " + apiKey);
        https.addHeader("Content-Type", "application/json");
        https.setTimeout(30000);

        int httpCode = https.POST(jsonStr);

        if (httpCode == 200) {
            String resp = https.getString();
            
            DynamicJsonDocument respDoc(3072);
            DeserializationError error = deserializeJson(respDoc, resp);
            
            if (error) {
                Serial.printf("[AI] ⚠️  Parse error: %s\n", error.c_str());
                https.end();
                return false;
            }
            
            if (respDoc.containsKey("choices")) {
                response = respDoc["choices"][0]["message"]["content"].as<String>();
                Serial.printf("[AI] ✓ Response: %s\n", response.c_str());
                https.end();
                return true;
            }
        }
        
        Serial.printf("[AI] ⚠️  Failed: HTTP %d\n", httpCode);
        if (httpCode > 0) {
            Serial.println(https.getString());
        }
        https.end();
        return false;
    }

    bool getClaudeResponse(const String& userMessage, String& response) {
        String apiKey = storage.getClaudeKey();
        if (apiKey.length() == 0) {
            response = "Claude API key not configured";
            return false;
        }

        WiFiClientSecure client;
        client.setInsecure();
        HTTPClient https;

        DynamicJsonDocument doc(4096);
        doc["model"] = "claude-3-5-sonnet-20241022";
        doc["max_tokens"] = 150;
        
        JsonArray messages = doc.createNestedArray("messages");
        
        // Add conversation history
        for (const auto& entry : history) {
            JsonObject userMsg = messages.createNestedObject();
            userMsg["role"] = "user";
            userMsg["content"] = entry.user;
            
            JsonObject assistantMsg = messages.createNestedObject();
            assistantMsg["role"] = "assistant";
            assistantMsg["content"] = entry.assistant;
        }
        
        // Add current message
        JsonObject currentMsg = messages.createNestedObject();
        currentMsg["role"] = "user";
        currentMsg["content"] = userMessage;

        String jsonStr;
        serializeJson(doc, jsonStr);

        https.begin(client, CLAUDE_URL);
        https.addHeader("x-api-key", apiKey);
        https.addHeader("anthropic-version", "2023-06-01");
        https.addHeader("Content-Type", "application/json");

        int httpCode = https.POST(jsonStr);

        if (httpCode == 200) {
            String resp = https.getString();
            DynamicJsonDocument respDoc(4096);
            deserializeJson(respDoc, resp);
            response = respDoc["content"][0]["text"].as<String>();
            Serial.printf("[AI] ✓ Claude response: %s\n", response.c_str());
            https.end();
            return true;
        } else {
            Serial.printf("[AI] Claude API failed: %d\n", httpCode);
            Serial.println(https.getString());
            https.end();
            return false;
        }
    }

    bool getChatResponse(const String& userMessage, String& response) {
        AIServiceType currentService = storage.getAIService();
        
        if (currentService == AI_OPENAI) {
            return getOpenAIResponse(userMessage, response);
        } else {
            return getClaudeResponse(userMessage, response);
        }
    }

    bool textToSpeech(const String& text) {
        String apiKey = storage.getOpenAIKey();
        if (apiKey.length() == 0) {
            Serial.println("[AI] No OpenAI key for TTS");
            return false;
        }

        WiFiClientSecure client;
        client.setInsecure();
        HTTPClient https;
        https.setTimeout(30000);  // 30 second timeout for large TTS files

        DynamicJsonDocument doc(1024);
        doc["model"] = "gpt-4o-mini-tts";  // Faster & cheaper than tts-1!
        doc["input"] = text;
        doc["voice"] = "alloy";
        doc["response_format"] = "pcm";  // Raw PCM = no MP3 decode needed!

        String jsonStr;
        serializeJson(doc, jsonStr);

        https.begin(client, OPENAI_TTS_URL);
        https.addHeader("Authorization", "Bearer " + apiKey);
        https.addHeader("Content-Type", "application/json");

        int httpCode = https.POST(jsonStr);

        if (httpCode == 200) {
            // Open file first
            File file = SD.open(AUDIO_RESPONSE_FILE, FILE_WRITE);
            if (!file) {
                Serial.println("[AI] Failed to create TTS file");
                https.end();
                return false;
            }
            
            // Use writeToStream to automatically handle chunked encoding!
            Serial.println("[AI] Downloading TTS audio...");
            int bytesWritten = https.writeToStream(&file);
            
            file.flush();
            file.close();
            https.end();
            
            if (bytesWritten <= 0) {
                Serial.println("[AI] ERROR: No data downloaded!");
                return false;
            }
            
            // Verify file
            size_t expectedSize = bytesWritten;
            if (SD.exists(AUDIO_RESPONSE_FILE)) {
                File verify = SD.open(AUDIO_RESPONSE_FILE, FILE_READ);
                if (verify) {
                    size_t actualSize = verify.size();
                    
                    // Read first 16 bytes to check format
                    uint8_t header[16];
                    size_t headerRead = verify.read(header, 16);
                    verify.close();
                    
                    if (actualSize != expectedSize) {
                        Serial.printf("[AI] WARNING: File size mismatch! Expected %zu, got %zu\n", expectedSize, actualSize);
                    }
                    
                    // Show first bytes in hex
                    Serial.print("[AI] First bytes (hex): ");
                    for (int i = 0; i < headerRead && i < 16; i++) {
                        Serial.printf("%02X ", header[i]);
                    }
                    Serial.println();
                    
                    // Check for MP3 header (FF FB or FF F3 or FF F2 or ID3)
                    bool isMP3 = false;
                    if (headerRead >= 2) {
                        if ((header[0] == 0xFF && (header[1] & 0xE0) == 0xE0) || 
                            (header[0] == 'I' && header[1] == 'D' && header[2] == '3')) {
                            isMP3 = true;
                            Serial.println("[AI] ✓ Valid MP3 header detected");
                        } else {
                            Serial.println("[AI] ✗ WARNING: Not a valid MP3 header!");
                            // Show as ASCII too
                            Serial.print("[AI] First bytes (ASCII): ");
                            for (int i = 0; i < headerRead && i < 16; i++) {
                                Serial.print(header[i] >= 32 && header[i] < 127 ? (char)header[i] : '.');
                            }
                            Serial.println();
                        }
                    }
                }
            } else {
                Serial.println("[AI] ERROR: File not found after write!");
            }
            return true;
        } else {
            Serial.printf("[AI] TTS API failed: %d\n", httpCode);
            https.end();
            return false;
        }
    }

    void addToHistory(const String& user, const String& assistant) {
        ConversationEntry entry = {user, assistant};
        history.push_back(entry);
        if (history.size() > 10) history.erase(history.begin());
        saveHistory();
    }

    void saveHistory() {
        File file = SD.open(HISTORY_FILE, FILE_WRITE);
        if (!file) return;
        DynamicJsonDocument doc(8192);
        JsonArray arr = doc.to<JsonArray>();
        for (const auto& entry : history) {
            JsonObject obj = arr.createNestedObject();
            obj["user"] = entry.user;
            obj["assistant"] = entry.assistant;
        }
        serializeJson(doc, file);
        file.close();
    }

    void loadHistory() {
        history.clear();
        File file = SD.open(HISTORY_FILE, FILE_READ);
        if (!file) return;
        DynamicJsonDocument doc(8192);
        if (deserializeJson(doc, file)) { file.close(); return; }
        file.close();
        JsonArray arr = doc.as<JsonArray>();
        for (JsonObject obj : arr) {
            ConversationEntry entry = {obj["user"].as<String>(), obj["assistant"].as<String>()};
            history.push_back(entry);
        }
        Serial.printf("[AI] Loaded %d history entries\n", history.size());
    }

    bool initADC() {
        if (adc_initialized) return true;
        
        // Initialize ES7210 ADC for microphone recording
        // TODO: Add proper ES7210 initialization here
        Serial.println("[AI] ES7210 ADC initialization placeholder");
        
        adc_initialized = true;
        return true;
    }
    
    void deinitADC() {
        if (adc_initialized) {
            // Deinitialize ES7210
            adc_initialized = false;
            Serial.println("[AI] ES7210 ADC deinitialized");
        }
    }

public:
    AIService() : recording(false), i2s_rx_chan(NULL), initialized(false), es7210(ES7210_I2C_ADDR) {}

    void begin() {
        Serial.println("[AI] Initializing AI Service...");
        
        // Don't initialize ES7210 here - do it when recording starts
        // (I2C may not be ready yet)
        Serial.println("[AI] ES7210 will be initialized on first recording");
        
        initialized = true;
        loadHistory();
        
        Serial.println("[AI] Service initialized successfully");
        String openaiKey = storage.getOpenAIKey();
        Serial.printf("[AI] OpenAI Key: %s\n", openaiKey.length() > 0 ? "Set" : "NOT SET");
    }

    // Start recording audio
    bool startRecording() {
        if (is_recording) {
            Serial.println("[AI] Already recording");
            return false;
        }
        
        Serial.println("[AI] Starting recording...");
        
        // Tell audio player to pause I2S for recording
        extern AudioPlayer audioPlayer;
        audioPlayer.enableRecordingMode();
        
        // Initialize ES7210 with official register sequence
        if (!es7210.begin(&Wire)) {
            Serial.println("[AI] ES7210 init failed");
            audioPlayer.disableRecordingMode();
            return false;
        }
        
        Serial.println("[AI] ✓ ES7210 initialized and configured");
        
        // Initialize I2S NOW (audio player has released it)
        Serial.println("[AI] Initializing I2S for recording...");
        
        i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
        
        esp_err_t ret = i2s_new_channel(&chan_cfg, NULL, &i2s_rx_chan);
        if (ret != ESP_OK) {
            Serial.printf("[AI] ⚠️  Failed to create I2S channel: %d\n", ret);
            audioPlayer.disableRecordingMode();
            return false;
        }

        // Configure I2S TDM mode exactly like Espressif example
        i2s_tdm_config_t tdm_cfg = {
            .clk_cfg = {
                .sample_rate_hz = RECORD_SAMPLE_RATE,
                .clk_src = I2S_CLK_SRC_DEFAULT,
                .mclk_multiple = I2S_MCLK_MULTIPLE_256,
            },
            .slot_cfg = I2S_TDM_PHILIPS_SLOT_DEFAULT_CONFIG(
                (i2s_data_bit_width_t)RECORD_BITS,
                I2S_SLOT_MODE_STEREO,  // Required for TDM even with 4 channels
                (i2s_tdm_slot_mask_t)(I2S_TDM_SLOT0 | I2S_TDM_SLOT1 | I2S_TDM_SLOT2 | I2S_TDM_SLOT3)
            ),
            .gpio_cfg = {
                .mclk = (gpio_num_t)I2S_MCK,
                .bclk = (gpio_num_t)I2S_BCK,
                .ws   = (gpio_num_t)I2S_LRCK,
                .dout = (gpio_num_t)-1,  // No output, ES7210 is ADC only
                .din  = (gpio_num_t)I2S_DIN,
                .invert_flags = {
                    .mclk_inv = false,
                    .bclk_inv = false,
                    .ws_inv = false,
                },
            },
        };

        ret = i2s_channel_init_tdm_mode(i2s_rx_chan, &tdm_cfg);
        if (ret != ESP_OK) {
            Serial.printf("[AI] ⚠️  I2S TDM init failed: %d\n", ret);
            i2s_del_channel(i2s_rx_chan);
            i2s_rx_chan = NULL;
            audioPlayer.disableRecordingMode();
            return false;
        }

        Serial.println("[AI] ✓ I2S initialized for recording");
        
        // Open file for writing
        recording = true;
        is_recording = true;
        recordStartTime = millis();
        
        audioFile = SD.open(AUDIO_TEMP_FILE, FILE_WRITE);
        if (!audioFile) {
            Serial.println("[AI] Failed to open audio file");
            i2s_channel_disable(i2s_rx_chan);
            i2s_del_channel(i2s_rx_chan);
            i2s_rx_chan = NULL;
            recording = false;
            is_recording = false;
            audioPlayer.disableRecordingMode();
            return false;
        }

        // Write WAV header for 16kHz MONO (Whisper-optimized)
        WAVHeader header;
        header.numChannels = 1;  // MONO - using CH2 only
        header.sampleRate = RECORD_SAMPLE_RATE;
        header.byteRate = RECORD_SAMPLE_RATE * 1 * (RECORD_BITS / 8);
        header.blockAlign = 1 * (RECORD_BITS / 8);
        header.dataSize = 0;
        header.fileSize = sizeof(WAVHeader) - 8;
        
        audioFile.write((uint8_t*)&header, sizeof(WAVHeader));
        recordedBytes = 0;

        // Enable I2S channel
        ret = i2s_channel_enable(i2s_rx_chan);
        if (ret != ESP_OK) {
            Serial.printf("[AI] Failed to enable I2S: %d\n", ret);
            audioFile.close();
            i2s_del_channel(i2s_rx_chan);
            i2s_rx_chan = NULL;
            recording = false;
            is_recording = false;
            audioPlayer.disableRecordingMode();
            return false;
        }
        
        // Wait for I2S and ES7210 to stabilize
        delay(100);

        Serial.println("[AI] ✓ Recording started successfully");
        return true;
    }

    // Record audio chunk (call in loop) - extract best channel (CH2)
    void recordLoop() {
        if (!recording || !i2s_rx_chan) return;

        // Check timeout
        if (millis() - recordStartTime > MAX_RECORD_TIME_MS) {
            Serial.println("[AI] Max recording time reached");
            stopRecording();
            return;
        }

        // Read RAW samples from ES7210 (4 channels)
        static int16_t i2s_buffer[RECORD_BUFFER_SIZE];
        size_t bytes_read = 0;
        
        esp_err_t ret = i2s_channel_read(i2s_rx_chan, i2s_buffer, sizeof(i2s_buffer), 
                                          &bytes_read, pdMS_TO_TICKS(100));
        
        if (ret == ESP_OK && bytes_read > 0) {
            // Extract ONLY CH2 (best channel) for mono WAV
            // TDM format: [CH0, CH1, CH2, CH3, CH0, CH1, CH2, CH3, ...]
            int16_t mono_buffer[RECORD_BUFFER_SIZE / 4];
            int out_idx = 0;
            
            for (size_t i = 2; i < bytes_read / sizeof(int16_t); i += 4) {
                mono_buffer[out_idx++] = i2s_buffer[i];  // Take CH2 only
            }
            
            size_t mono_bytes = out_idx * sizeof(int16_t);
            audioFile.write((uint8_t*)mono_buffer, mono_bytes);
            recordedBytes += mono_bytes;
            
            // Log progress every second
            if (recordedBytes % (RECORD_SAMPLE_RATE * 2) < mono_bytes) {
                float seconds = (float)recordedBytes / (RECORD_SAMPLE_RATE * 2);
                Serial.printf("[AI] Recording: %.1fs\n", seconds);
            }
        }
    }

    // Stop recording and finalize WAV file
    bool stopRecording() {
        if (!recording) return false;
        
        Serial.println("[AI] Stopping recording...");
        recording = false;
        is_recording = false;

        // Disable and delete I2S channel
        if (i2s_rx_chan) {
            i2s_channel_disable(i2s_rx_chan);
            i2s_del_channel(i2s_rx_chan);
            i2s_rx_chan = NULL;
            Serial.println("[AI] ✓ I2S channel released");
        }

        // Update WAV header with actual recorded size
        if (audioFile) {
            audioFile.seek(0);
            WAVHeader header;
            header.numChannels = 1;  // MONO
            header.sampleRate = RECORD_SAMPLE_RATE;
            header.byteRate = RECORD_SAMPLE_RATE * 1 * (RECORD_BITS / 8);
            header.blockAlign = 1 * (RECORD_BITS / 8);
            header.dataSize = recordedBytes;
            header.fileSize = recordedBytes + sizeof(WAVHeader) - 8;
            
            audioFile.write((uint8_t*)&header, sizeof(WAVHeader));
            audioFile.close();

            float duration = (float)recordedBytes / (RECORD_SAMPLE_RATE * 2);
            Serial.printf("[AI] ✓ Recorded %.1fs (%d bytes, 16kHz mono CH2 - Whisper optimized)\n", duration, recordedBytes);
        }
        
        // Give audio player back I2S control
        extern AudioPlayer audioPlayer;
        audioPlayer.disableRecordingMode();
        
        Serial.println("[AI] Recording stopped, I2S restored to audio player");
        return true;
    }

    // Process audio with OpenAI - WITH IMMEDIATE UI FEEDBACK
    bool processAudio(String& transcription, String& response) {
        if (!SD.exists(AUDIO_TEMP_FILE)) {
            Serial.println("[AI] ⚠️  No audio file found");
            return false;
        }

        // Step 1: Transcription
        Serial.println("[AI] Step 1: Transcribing audio...");
        if (!transcribeAudio(transcription)) {
            Serial.println("[AI] ⚠️  Transcription FAILED");
            return false;
        }
        
        // IMMEDIATELY show transcription in UI (user sees progress!)
        extern void ui_aibot_add_user_message(const char* text);
        ui_aibot_add_user_message(transcription.c_str());
        lv_timer_handler();
        
        // Step 2: Chat (user already sees what they said)
        extern void ui_aibot_set_status(const char* text);
        ui_aibot_set_status("Getting response...");
        lv_timer_handler();
        
        Serial.println("[AI] Step 2: Getting chat response...");
        if (!getChatResponse(transcription, response)) {
            Serial.println("[AI] ⚠️  Chat response FAILED");
            return false;
        }
        
        // IMMEDIATELY show response in UI (don't wait for TTS!)
        extern void ui_aibot_add_ai_message(const char* text);
        ui_aibot_add_ai_message(response.c_str());
        lv_timer_handler();

        // Step 3: TTS (user already read the answer, TTS is bonus)
        ui_aibot_set_status("Generating voice...");
        lv_timer_handler();
        
        Serial.println("[AI] Step 3: Converting to speech...");
        if (!textToSpeech(response)) {
            Serial.println("[AI] ⚠️  TTS FAILED (continuing anyway)");
            // User already has text, so this is OK
        } else {
            Serial.println("[AI] ✓ TTS completed");
        }

        addToHistory(transcription, response);
        
        ui_aibot_set_status("Ready");
        lv_timer_handler();
        
        Serial.println("[AI] ✓ All steps completed successfully");
        return true;
    }

    // Get response audio file path
    const char* getResponseAudioPath() {
        return AUDIO_RESPONSE_FILE;
    }
    
    // Get recorded audio file path
    const char* getRecordedAudioPath() {
        return AUDIO_TEMP_FILE;
    }

    // Delete temporary audio files
    void cleanupAudioFiles() {
        if (SD.exists(AUDIO_TEMP_FILE)) SD.remove(AUDIO_TEMP_FILE);
        if (SD.exists(AUDIO_RESPONSE_FILE)) SD.remove(AUDIO_RESPONSE_FILE);
        Serial.println("[AI] Audio files cleaned up");
    }

    // Get conversation history
    int getHistoryCount() { return history.size(); }
    String getHistoryUser(int idx) { return (idx >= 0 && idx < history.size()) ? history[idx].user : ""; }
    String getHistoryAssistant(int idx) { return (idx >= 0 && idx < history.size()) ? history[idx].assistant : ""; }
    void clearHistory() { history.clear(); saveHistory(); }
};

// Declare global instance (defined in SmartRadio.ino)
extern AIService aiService;

#endif // AI_SERVICE_H
