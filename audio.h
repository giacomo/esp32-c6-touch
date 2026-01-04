#ifndef AUDIO_H
#define AUDIO_H

#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>

#include "config.h"
#include "es8311.h"
#include "ESP_I2S.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

#include "AudioFileSourceBuffer.h"
#include "AudioGeneratorMP3.h"
#include "AudioOutput.h"

// =============================================================================
// Config
// =============================================================================

#define AUDIO_BUFFER_SIZE            512

#define RB_SIZE                      (80 * 1024)
#define RB_MIN_START                 (32 * 1024)

#define DL_TASK_STACK                4096
#define DL_TASK_PRIO                 3      // Higher than loop() which is 1

#define DEC_TASK_STACK               8192
#define DEC_TASK_PRIO                4      // Highest priority for smooth audio

#define DL_STALL_TIMEOUT_MS          30000
#define DL_MAX_RECONNECTS            3
#define DL_RECONNECT_DELAY_MS        2000
#define HTTP_TIMEOUT_MS              10000

// =============================================================================
// Helpers
// =============================================================================

static bool parseUrl(const String& url, String& host, uint16_t& port, String& path) {
    String u = url;
    if (u.startsWith("https://")) return false;
    if (u.startsWith("http://")) u = u.substring(7);
    int slash = u.indexOf('/');
    String hostPort = (slash >= 0) ? u.substring(0, slash) : u;
    path = (slash >= 0) ? u.substring(slash) : "/";
    int colon = hostPort.indexOf(':');
    if (colon >= 0) {
        host = hostPort.substring(0, colon);
        port = (uint16_t)hostPort.substring(colon + 1).toInt();
    } else {
        host = hostPort;
        port = 80;
    }
    return host.length() > 0;
}

// =============================================================================
// AudioOutput
// =============================================================================

class AudioOutputI2SCustom : public AudioOutput {
private:
    I2SClass* i2s_ptr = nullptr;
    int16_t buffer[AUDIO_BUFFER_SIZE];
    int bufferIdx = 0;
    float gainF = 1.0f;

public:
    void setI2S(I2SClass* i2s) { i2s_ptr = i2s; }
    bool begin() { bufferIdx = 0; return true; }
    bool stop() {
        if (bufferIdx > 0 && i2s_ptr) {
            i2s_ptr->write((uint8_t*)buffer, bufferIdx * sizeof(int16_t));
            bufferIdx = 0;
        }
        return true;
    }
    bool SetRate(int) { return true; }
    bool SetBitsPerSample(int) { return true; }
    bool SetChannels(int) { return true; }
    bool SetGain(float f) { gainF = f; return true; }

    bool ConsumeSample(int16_t sample[2]) {
        if (!i2s_ptr) return false;
        int32_t mono = ((int32_t)sample[0] + (int32_t)sample[1]) / 2;
        mono = (int32_t)(mono * gainF);
        if (mono > 32767) mono = 32767;
        if (mono < -32768) mono = -32768;
        buffer[bufferIdx++] = (int16_t)mono;
        if (bufferIdx >= AUDIO_BUFFER_SIZE) {
            i2s_ptr->write((uint8_t*)buffer, bufferIdx * sizeof(int16_t));
            bufferIdx = 0;
        }
        return true;
    }
};

// =============================================================================
// RAM Ringbuffer
// =============================================================================

class AudioFileSourceRingRAM : public AudioFileSource {
private:
    uint8_t* rb = nullptr;
    size_t rbSize = 0, rd = 0, wr = 0, avail = 0;
    SemaphoreHandle_t mux = nullptr;
    volatile bool* runFlag = nullptr;

public:
    bool begin(size_t sz, volatile bool* run) {
        rbSize = sz; runFlag = run;
        mux = xSemaphoreCreateMutex();
        rb = (uint8_t*)heap_caps_malloc(rbSize, MALLOC_CAP_8BIT);
        return mux && rb;
    }
    void reset() {
        if (mux) { xSemaphoreTake(mux, portMAX_DELAY); rd = wr = avail = 0; xSemaphoreGive(mux); }
    }
    void end() {
        if (rb) { heap_caps_free(rb); rb = nullptr; }
        if (mux) { vSemaphoreDelete(mux); mux = nullptr; }
    }
    void writeBytes(const uint8_t* data, size_t n) {
        if (!rb || !mux || !n) return;
        xSemaphoreTake(mux, portMAX_DELAY);
        if (n > rbSize) { data += n - rbSize; n = rbSize; }
        size_t free = rbSize - avail;
        if (n > free) { size_t drop = n - free; rd = (rd + drop) % rbSize; avail -= drop; }
        size_t first = min(n, rbSize - wr);
        memcpy(rb + wr, data, first);
        if (n > first) memcpy(rb, data + first, n - first);
        wr = (wr + n) % rbSize;
        avail += n;
        xSemaphoreGive(mux);
    }
    size_t bytesAvailable() {
        if (!mux) return 0;
        xSemaphoreTake(mux, portMAX_DELAY);
        size_t a = avail;
        xSemaphoreGive(mux);
        return a;
    }
    bool isOpen() override { return rb != nullptr; }
    uint32_t read(void* data, uint32_t len) override {
        if (!rb || !mux) return 0;
        // Wait for data with timeout
        for (int i = 0; i < 100 && runFlag && *runFlag; i++) {
            xSemaphoreTake(mux, portMAX_DELAY);
            size_t a = avail;
            xSemaphoreGive(mux);
            if (a > 0) break;
            vTaskDelay(pdMS_TO_TICKS(2));
        }
        if (!runFlag || !*runFlag) return 0;
        xSemaphoreTake(mux, portMAX_DELAY);
        if (!avail) { xSemaphoreGive(mux); return 0; }
        size_t toRead = min((size_t)len, min(avail, (size_t)1024));
        size_t first = min(toRead, rbSize - rd);
        memcpy(data, rb + rd, first);
        if (toRead > first) memcpy((uint8_t*)data + first, rb, toRead - first);
        rd = (rd + toRead) % rbSize;
        avail -= toRead;
        xSemaphoreGive(mux);
        return toRead;
    }
    bool seek(int32_t, int) override { return false; }
    bool close() override { return true; }
    uint32_t getSize() override { return 0xFFFFFFFFUL; }
    uint32_t getPos() override { return 0; }
};

// =============================================================================
// AudioPlayer
// =============================================================================

class AudioPlayer {
private:
    I2SClass i2s;
    AudioOutputI2SCustom audioOut;
    AudioFileSourceRingRAM ringSrc;
    AudioFileSourceBuffer* buff = nullptr;
    AudioGeneratorMP3* mp3 = nullptr;

    String streamUrl, streamHost, streamPath;
    uint16_t streamPort = 80;
    int icyMetaInterval = 0;

    volatile bool streamActive = false;
    volatile bool dlTaskRun = false;
    volatile bool decTaskRun = false;
    TaskHandle_t dlTaskHandle = nullptr;
    TaskHandle_t decTaskHandle = nullptr;

    volatile bool playing = false;
    volatile bool is_streaming = false;
    int volume = 50;
    String current_name = "";
    unsigned long play_start_time = 0;

    es8311_handle_t es_handle = nullptr;
    bool codec_initialized = false;
    bool i2s_initialized = false;

    static void dlTaskThunk(void* arg) { ((AudioPlayer*)arg)->dlTask(); }
    static void decTaskThunk(void* arg) { ((AudioPlayer*)arg)->decTask(); }

    void dlTask() {
        Serial.println("[DL] Started");
        WiFiClient client;
        client.setTimeout(HTTP_TIMEOUT_MS);
        uint8_t buf[2048];
        bool synced = false;
        size_t discarded = 0, bytesUntilMeta = 0;
        unsigned long lastDataMs = 0;
        int reconnects = 0;

        while (dlTaskRun && streamActive) {
            IPAddress ip;
            if (!WiFi.hostByName(streamHost.c_str(), ip)) {
                vTaskDelay(pdMS_TO_TICKS(DL_RECONNECT_DELAY_MS));
                continue;
            }
            if (!client.connect(ip, streamPort)) {
                if (++reconnects >= DL_MAX_RECONNECTS) { streamActive = false; break; }
                vTaskDelay(pdMS_TO_TICKS(DL_RECONNECT_DELAY_MS));
                continue;
            }

            client.printf("GET %s HTTP/1.1\r\nHost: %s\r\nUser-Agent: SmartRadio/1.0\r\nIcy-MetaData: 1\r\nConnection: close\r\n\r\n",
                         streamPath.c_str(), streamHost.c_str());

            String line = client.readStringUntil('\n');
            if (line.indexOf("200") < 0 && line.indexOf("301") < 0 && line.indexOf("302") < 0) {
                client.stop();
                if (++reconnects >= DL_MAX_RECONNECTS) { streamActive = false; break; }
                vTaskDelay(pdMS_TO_TICKS(DL_RECONNECT_DELAY_MS));
                continue;
            }

            if (line.indexOf("301") >= 0 || line.indexOf("302") >= 0) {
                String loc;
                while (client.connected()) {
                    line = client.readStringUntil('\n'); line.trim();
                    if (!line.length()) break;
                    if (line.startsWith("Location:") || line.startsWith("location:")) {
                        loc = line.substring(9); loc.trim();
                    }
                }
                client.stop();
                if (loc.length()) { parseUrl(loc, streamHost, streamPort, streamPath); continue; }
            }

            icyMetaInterval = 0;
            while (client.connected()) {
                line = client.readStringUntil('\n'); line.trim();
                if (!line.length()) break;
                String low = line; low.toLowerCase();
                if (low.startsWith("icy-metaint:")) icyMetaInterval = line.substring(12).toInt();
            }
            bytesUntilMeta = icyMetaInterval > 0 ? icyMetaInterval : 0;
            synced = false; discarded = 0; lastDataMs = millis(); reconnects = 0;

            while (dlTaskRun && streamActive && client.connected()) {
                if (millis() - lastDataMs > DL_STALL_TIMEOUT_MS) break;

                int avail = client.available();
                if (avail <= 0) { 
                    vTaskDelay(pdMS_TO_TICKS(2));  // Short delay when no data
                    continue; 
                }

                if (icyMetaInterval > 0 && bytesUntilMeta == 0) {
                    uint8_t metaLen;
                    if (client.readBytes(&metaLen, 1) == 1) {
                        size_t ms = metaLen * 16;
                        while (ms > 0) { size_t g = client.readBytes(buf, min(ms, sizeof(buf))); if (!g) break; ms -= g; }
                        bytesUntilMeta = icyMetaInterval;
                    }
                    continue;
                }

                size_t toRead = min((size_t)avail, sizeof(buf));
                if (icyMetaInterval > 0) toRead = min(toRead, bytesUntilMeta);
                size_t got = client.readBytes(buf, toRead);
                if (!got) continue;

                lastDataMs = millis();
                if (icyMetaInterval > 0) bytesUntilMeta -= got;

                const uint8_t* p = buf; size_t n = got;
                if (!synced) {
                    for (size_t i = 0; i + 1 < n; i++) {
                        if ((p[i] == 0xFF && (p[i+1] & 0xE0) == 0xE0) ||
                            (i+2 < n && p[i] == 'I' && p[i+1] == 'D' && p[i+2] == '3')) {
                            synced = true; p += i; n -= i; break;
                        }
                    }
                    if (!synced) { discarded += n; if (discarded >= 16384) synced = true; continue; }
                }
                if (n) ringSrc.writeBytes(p, n);
                // No delay here - download as fast as possible
            }

            client.stop();
            if (dlTaskRun && streamActive) {
                if (++reconnects >= DL_MAX_RECONNECTS) streamActive = false;
                else vTaskDelay(pdMS_TO_TICKS(DL_RECONNECT_DELAY_MS));
            }
        }
        Serial.println("[DL] Ended");
        vTaskDelete(nullptr);
    }

    void decTask() {
        Serial.println("[DEC] Started");
        while (decTaskRun) {
            if (playing && mp3 && mp3->isRunning()) {
                // Run decoder without delays for smooth audio
                if (!mp3->loop()) {
                    if (!streamActive) playing = false;
                }
            } else {
                // Only delay when not actively decoding
                vTaskDelay(pdMS_TO_TICKS(5));
            }
        }
        Serial.println("[DEC] Ended");
        vTaskDelete(nullptr);
    }

    void cleanupInternal() {
        streamActive = false;
        dlTaskRun = false;
        decTaskRun = false;
        vTaskDelay(pdMS_TO_TICKS(250));
        if (mp3) { mp3->stop(); delete mp3; mp3 = nullptr; }
        if (buff) { delete buff; buff = nullptr; }
        ringSrc.reset();
    }

    bool initCodec() {
        es_handle = es8311_create(I2C_NUM_0, ES8311_ADDRRES_0);
        if (!es_handle) return false;
        const es8311_clock_config_t clk = { false, false, true, 44100*256, 44100 };
        if (es8311_init(es_handle, &clk, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16) != ESP_OK) return false;
        es8311_voice_volume_set(es_handle, volume, NULL);
        es8311_microphone_config(es_handle, false);
        codec_initialized = true;
        return true;
    }

    bool initI2S() {
        if (i2s_initialized) return true;  // Already initialized
        
        Serial.println("[Audio] Initializing I2S for playback...");
        i2s.setPins(I2S_BCK, I2S_LRCK, I2S_DOUT, I2S_DIN, I2S_MCK);
        if (!i2s.begin(I2S_MODE_STD, 44100, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) {
            Serial.println("[Audio] I2S init failed!");
            return false;
        }
        i2s_initialized = true;
        Serial.println("[Audio] I2S initialized");
        return true;
    }
    
    // Allow temporary I2S reconfiguration for recording
    void pauseI2S() {
        if (i2s_initialized) {
            i2s.end();
            i2s_initialized = false;
            Serial.println("[Audio] I2S paused for recording");
        }
    }
    
    bool resumeI2S() {
        if (!i2s_initialized) {
            Serial.println("[Audio] Resuming I2S...");
            return initI2S();
        }
        return true;
    }
    
public:
    // Public method to change I2S sample rate (for TTS vs radio)
    bool reinitI2S(int sampleRate) {
        Serial.printf("[Audio] Reinitializing I2S to %dHz...\n", sampleRate);
        if (i2s_initialized) {
            i2s.end();
            i2s_initialized = false;
        }
        i2s.setPins(I2S_BCK, I2S_LRCK, I2S_DOUT, I2S_DIN, I2S_MCK);
        if (!i2s.begin(I2S_MODE_STD, sampleRate, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) {
            Serial.println("[Audio] I2S reinit failed!");
            return false;
        }
        i2s_initialized = true;
        Serial.println("[Audio] I2S reinitialized");
        return true;
    }
    
    bool begin() {
        Wire.begin(I2C_SDA, I2C_SCL);
        if (!ringSrc.begin(RB_SIZE, &streamActive)) return false;
        
        // Initialize codec (ES8311)
        initCodec();
        
        // Initialize I2S NOW (once at boot)
        if (!initI2S()) return false;
        
        audioOut.setI2S(&i2s);
        audioOut.SetGain(volume / 100.0f);
        pinMode(AUDIO_PA, OUTPUT);
        digitalWrite(AUDIO_PA, LOW);
        
        Serial.println("[Audio] Initialized with I2S ready");
        return true;
    }

    bool playStream(const char* url, const char* name = "") {
        stop();
        if (WiFi.status() != WL_CONNECTED) return false;

        // I2S is already initialized - no need to init here
        if (!i2s_initialized) {
            Serial.println("[Audio] ERROR: I2S not initialized!");
            return false;
        }

        streamUrl = String(url);
        if (streamUrl.startsWith("https://")) streamUrl.replace("https://", "http://");
        if (!parseUrl(streamUrl, streamHost, streamPort, streamPath)) return false;

        current_name = name;
        ringSrc.reset();
        streamActive = true;
        dlTaskRun = true;
        xTaskCreate(dlTaskThunk, "dl", DL_TASK_STACK, this, DL_TASK_PRIO, &dlTaskHandle);

        unsigned long t0 = millis();
        while (millis() - t0 < 30000 && streamActive) {
            if (ringSrc.bytesAvailable() >= RB_MIN_START) break;
            vTaskDelay(pdMS_TO_TICKS(100));
        }

        size_t a0 = ringSrc.bytesAvailable();
        Serial.printf("[Audio] Buffered: %uKB\n", (unsigned)(a0/1024));
        if (a0 < 8192) { 
            cleanupInternal(); 
            return false; 
        }

        buff = new AudioFileSourceBuffer(&ringSrc, 4096);
        mp3 = new AudioGeneratorMP3();
        if (!mp3->begin(buff, &audioOut)) { 
            cleanupInternal(); 
            return false; 
        }

        decTaskRun = true;
        xTaskCreate(decTaskThunk, "dec", DEC_TASK_STACK, this, DEC_TASK_PRIO, &decTaskHandle);

        digitalWrite(AUDIO_PA, HIGH);
        playing = true;
        is_streaming = true;
        play_start_time = millis();
        Serial.println("[Audio] Playing!");
        return true;
    }

    bool play(const char* url, const char* name = "") { return playStream(url, name); }

    void stop() {
        if (!playing && !is_streaming && !streamActive) return;
        
        Serial.println("[Audio] Stopping...");
        playing = false;
        is_streaming = false;
        digitalWrite(AUDIO_PA, LOW);
        cleanupInternal();
        play_start_time = 0;
        
        // DON'T deinitialize I2S - keep it ready
        Serial.println("[Audio] Stopped (I2S remains initialized)");
    }

    bool loop() { return playing; }

    void setVolume(int vol) {
        volume = constrain(vol, 0, 100);
        if (es_handle) es8311_voice_volume_set(es_handle, volume, NULL);
        audioOut.SetGain(volume / 100.0f);
    }
    
    void enableSpeaker() {
        digitalWrite(AUDIO_PA, HIGH);
        delay(10);  // Let speaker amp stabilize
        if (es_handle) es8311_voice_volume_set(es_handle, volume, NULL);
    }
    
    void disableSpeaker() {
        digitalWrite(AUDIO_PA, LOW);
    }

    int getVolume() { return volume; }
    bool isPlaying() { return playing; }
    bool isStreaming() { return is_streaming; }
    String getCurrentName() { return current_name; }
    String getCurrentURL() { return streamUrl; }

    unsigned long getPlayTimeSeconds() {
        if (!playing || !play_start_time) return 0;
        return (millis() - play_start_time) / 1000;
    }

    String getPlayTimeString() {
        unsigned long s = getPlayTimeSeconds();
        char buf[16];
        snprintf(buf, sizeof(buf), "%02lu:%02lu", s/60, s%60);
        return String(buf);
    }

    int getBufferLevel() {
        return (int)min(100UL, (ringSrc.bytesAvailable() * 100UL) / RB_MIN_START);
    }

    bool isBufferLow() { return ringSrc.bytesAvailable() < (RB_MIN_START / 4); }

    void end() {
        stop();
        ringSrc.end();
        // DON'T call deinitI2S() - let it stay initialized
        if (es_handle) { es8311_delete(es_handle); es_handle = nullptr; }
    }

    // Expose I2S control for AIBot recording
    void enableRecordingMode() {
        // Stop playback if active
        if (playing) stop();
        // Pause I2S so AIBot can use it
        pauseI2S();
    }
    
    void disableRecordingMode() {
        // Resume I2S for playback
        resumeI2S();
    }
    
    I2SClass* getI2S() { return &i2s; }  // For AIBot direct access
    AudioOutputI2SCustom* getAudioOutput() { return &audioOut; }  // For WAV playback
};

AudioPlayer audioPlayer;

// Simple WAV file playback using AudioOutputI2S (proper ES8311/speaker control)
void playWAVDirect(File& wavFile) {
    // File should already be positioned after WAV header (byte 44)
    const size_t bufferSize = 512;
    uint8_t buffer[bufferSize];
    
    Serial.println("[WAV] Starting playback...");
    Serial.printf("[WAV] Volume: %d%%\n", audioPlayer.getVolume());
    
    // Use AudioOutputI2S which properly controls ES8311 and speaker
    AudioOutputI2SCustom* output = audioPlayer.getAudioOutput();
    if (!output) {
        Serial.println("[WAV] ERROR: No audio output available!");
        return;
    }
    
    size_t totalBytes = 0;
    size_t totalSamples = 0;
    
    while (wavFile.available()) {
        size_t bytesRead = wavFile.read(buffer, bufferSize);
        if (bytesRead == 0) break;
        
        // Convert mono to stereo by duplicating samples
        // WAV is mono 16-bit: [L0] [L1] [L2]...
        // Need stereo: [L0] [L0] [L1] [L1] [L2] [L2]...
        int16_t* samples = (int16_t*)buffer;
        size_t sampleCount = bytesRead / 2;
        
        for (size_t i = 0; i < sampleCount; i++) {
            int16_t sample = samples[i];
            // ConsumeSample expects stereo pair [left, right]
            int16_t stereoPair[2] = { sample, sample };  // Duplicate mono to stereo
            output->ConsumeSample(stereoPair);
        }
        
        totalBytes += bytesRead;
        totalSamples += sampleCount;
        
        // Keep UI responsive every 4KB
        if (totalBytes % 4096 == 0) {
            lv_timer_handler();
            yield();
        }
    }
    
    Serial.printf("[WAV] Played %zu bytes (%zu samples, %.1fs)\n", 
                  totalBytes, totalSamples, totalSamples / 48000.0);
}

// Play local MP3 file from SD card (for general use - radio streams, etc)
bool playMP3Local(const char* filePath) {
    if (!SD.exists(filePath)) {
        Serial.printf("[MP3] File not found: %s\n", filePath);
        return false;
    }
    
    File mp3File = SD.open(filePath, FILE_READ);
    if (!mp3File) {
        Serial.printf("[MP3] Cannot open: %s\n", filePath);
        return false;
    }
    
    size_t fileSize = mp3File.size();
    Serial.printf("[MP3] Playing %s (%zu bytes)\n", filePath, fileSize);
    
    // Create file source wrapper
    class AudioFileSourceSDFile : public AudioFileSource {
    private:
        File file;
    public:
        AudioFileSourceSDFile(File f) : file(f) {}
        virtual ~AudioFileSourceSDFile() { file.close(); }
        virtual uint32_t read(void *data, uint32_t len) override {
            return file.read((uint8_t*)data, len);
        }
        virtual bool seek(int32_t pos, int dir) override {
            if (dir == SEEK_SET) return file.seek(pos);
            else if (dir == SEEK_CUR) return file.seek(file.position() + pos);
            else if (dir == SEEK_END) return file.seek(file.size() + pos);
            return false;
        }
        virtual bool close() override { file.close(); return true; }
        virtual bool isOpen() override { return file; }
        virtual uint32_t getSize() override { return file.size(); }
        virtual uint32_t getPos() override { return file.position(); }
    };
    
    AudioFileSourceSDFile* source = new AudioFileSourceSDFile(mp3File);
    AudioGeneratorMP3* mp3 = new AudioGeneratorMP3();
    AudioOutputI2SCustom* output = audioPlayer.getAudioOutput();
    
    Serial.println("[MP3] Preparing audio output...");
    audioPlayer.enableSpeaker();
    delay(50);
    
    int vol = audioPlayer.getVolume();
    audioPlayer.setVolume(vol);
    Serial.printf("[MP3] Speaker enabled, volume=%d%%\n", vol);
    
    Serial.println("[MP3] Starting playback...");
    
    if (!mp3->begin(source, output)) {
        Serial.println("[MP3] Failed to start decoder");
        delete mp3;
        delete source;
        return false;
    }
    
    // Playback loop
    while (mp3->isRunning()) {
        if (!mp3->loop()) {
            mp3->stop();
            break;
        }
        lv_timer_handler();
        yield();
    }
    
    Serial.println("[MP3] Playback complete");
    mp3->stop();
    delete mp3;
    delete source;
    
    return true;
}

// Play local PCM file from SD card (TTS output - super fast, no decoding!)
bool playPCMLocal(const char* filePath) {
    if (!SD.exists(filePath)) {
        Serial.printf("[PCM] File not found: %s\n", filePath);
        return false;
    }
    
    File pcmFile = SD.open(filePath, FILE_READ);
    if (!pcmFile) {
        Serial.printf("[PCM] Cannot open: %s\n", filePath);
        return false;
    }
    
    size_t fileSize = pcmFile.size();
    
    if (fileSize < 100) {
        Serial.println("[PCM] ERROR: File too small, probably corrupted!");
        pcmFile.close();
        return false;
    }
    
    // OpenAI TTS PCM: 24kHz, 16-bit, mono, little-endian
    if (!audioPlayer.reinitI2S(24000)) {
        Serial.println("[PCM] Failed to reinit I2S!");
        pcmFile.close();
        return false;
    }
    
    // Enable speaker
    audioPlayer.enableSpeaker();
    delay(50);
    
    int vol = audioPlayer.getVolume();
    audioPlayer.setVolume(vol);
    
    // Direct I2S streaming - NO DECODER NEEDED!
    I2SClass* i2s = audioPlayer.getI2S();
    int16_t buffer[512];  // PCM samples
    
    while (pcmFile.available()) {
        size_t bytesRead = pcmFile.read((uint8_t*)buffer, sizeof(buffer));
        if (bytesRead > 0) {
            // Direct write to I2S - samples are already in correct format!
            i2s->write((uint8_t*)buffer, bytesRead);
            
            // Keep UI responsive
            lv_timer_handler();
            yield();
        }
    }
    
    pcmFile.close();
    
    // Restore I2S to 44.1kHz for radio
    audioPlayer.reinitI2S(44100);
    
    return true;
}

#endif // AUDIO_H
