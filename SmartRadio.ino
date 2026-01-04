// =============================================================================
// SmartRadio - ESP32-C6 Touch LCD 1.83"
// Modern UI with Internet Radio, AI Bot, Calculator, and Info Apps
// Build: v3.9 - AXP2101 PMU power management
// =============================================================================

#include <lvgl.h>
#include <Arduino_GFX_Library.h>
#include <time.h>
#include "Arduino_DriveBus_Library.h"
#include "HWCDC.h"

// Define chip BEFORE including XPowersLib
#define XPOWERS_CHIP_AXP2101
#include "XPowersLib.h"  // Replace XL9555/AW9364 includes

// Project modules
#include "config.h"
#include "storage.h"
#include "wifi_manager.h"
#include "audio.h"
#include "ui_styles.h"
#include "lang.h"
#include "ui_common.h"
#include "ui_radio.h"
#include "ui_calc.h"
#include "ui_info.h"
#include "ai_service.h"
#include "ui_aibot.h"
#include "ui_nowplaying.h"
#include "ui_main.h"

// =============================================================================
// Hardware Objects
// =============================================================================

HWCDC USBSerial;

Arduino_DataBus* bus = new Arduino_HWSPI(LCD_DC, LCD_CS, LCD_SCK, LCD_MOSI);
Arduino_GFX* gfx = new Arduino_ST7789(
    bus, LCD_RST, 0 /* rotation */, true /* IPS */,
    LCD_WIDTH, LCD_HEIGHT);

std::shared_ptr<Arduino_IIC_DriveBus> IIC_Bus =
    std::make_shared<Arduino_HWIIC>(TOUCH_SDA, TOUCH_SCL, &Wire);

void Arduino_IIC_Touch_Interrupt(void);

std::unique_ptr<Arduino_IIC> CST816T(new Arduino_CST816x(
    IIC_Bus, CST816T_DEVICE_ADDRESS, -1, TOUCH_INT, Arduino_IIC_Touch_Interrupt));

void Arduino_IIC_Touch_Interrupt(void) {
    CST816T->IIC_Interrupt_Flag = true;
}

// Power Management (AXP2101)
XPowersPMU power;
static bool pmu_initialized = false;

// =============================================================================
// LVGL Buffers
// =============================================================================

static lv_disp_draw_buf_t draw_buf;
static lv_color_t* buf1 = nullptr;
static lv_color_t* buf2 = nullptr;

// =============================================================================
// Global AI Service Instance
// =============================================================================

AIService aiService;

// =============================================================================
// State Variables
// =============================================================================

static unsigned long last_status_update = 0;
static unsigned long last_lvgl_update = 0;
static int battery_percent = 100;
static bool ntp_synced = false;

// Brightness control via BOOT button + AXP2101
static int brightness_level = 1;  // 0=OFF, 1=ON
static int saved_dc3_voltage = 0;   // Will be read from board during init

static bool display_off = false;  // Display completely off state

static volatile bool pmu_irq_flag = false;

// NTP Configuration
#define NTP_SERVER "pool.ntp.org"
#define GMT_OFFSET_SEC 3600      // UTC+1 (Central Europe)
#define DAYLIGHT_OFFSET_SEC 0    // No DST adjustment

// =============================================================================
// Forward Declarations
// =============================================================================

void update_brightness();

// =============================================================================
// Display Flush Callback
// =============================================================================

void my_disp_flush(lv_disp_drv_t* disp, const lv_area_t* area, lv_color_t* color_p) {
    uint32_t w = (area->x2 - area->x1 + 1);
    uint32_t h = (area->y2 - area->y1 + 1);

    // Arduino_GFX handles byte swapping internally for ST7789
    gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t*)&color_p->full, w, h);

    lv_disp_flush_ready(disp);
}

// =============================================================================
// Touch Read Callback
// =============================================================================

void my_touchpad_read(lv_indev_drv_t* indev_driver, lv_indev_data_t* data) {
    int32_t touchX = CST816T->IIC_Read_Device_Value(
        CST816T->Arduino_IIC_Touch::Value_Information::TOUCH_COORDINATE_X);
    int32_t touchY = CST816T->IIC_Read_Device_Value(
        CST816T->Arduino_IIC_Touch::Value_Information::TOUCH_COORDINATE_Y);

    if (CST816T->IIC_Interrupt_Flag) {
        CST816T->IIC_Interrupt_Flag = false;
        
        // Wake up display if it's off
        if (display_off) {
            brightness_level = 1;
            update_brightness();
            USBSerial.println("[TOUCH] Display woken up by touch");
            data->state = LV_INDEV_STATE_REL;  // Ignore this touch event (wake-up only)
            return;
        }
        
        data->state = LV_INDEV_STATE_PR;

        if (touchX >= 0 && touchY >= 0) {
            data->point.x = touchX;
            data->point.y = touchY;
        }
    } else {
        data->state = LV_INDEV_STATE_REL;
    }
}

// =============================================================================
// LVGL Tick Timer
// =============================================================================

void lvgl_tick_cb(void* arg) {
    lv_tick_inc(LVGL_TICK_MS);
}

// =============================================================================
// App Callbacks
// =============================================================================

// Now Playing callbacks
void cb_nowplaying_stop() {
    USBSerial.println("Now Playing: Stop");
    audioPlayer.stop();
    ui_nowplaying_hide();
}

void cb_nowplaying_volume(int volume) {
    storage.saveVolume(volume);
    audioPlayer.setVolume(volume);
}

// Radio callbacks
void cb_radio_play(int station_index) {
    const char* url = storage.getStationURL(station_index);
    const char* name = storage.getStationName(station_index);
    if (url && strlen(url) > 0) {
        USBSerial.printf("Playing: %s\n", name);
        USBSerial.printf("URL: %s\n", url);
        if (audioPlayer.play(url, name)) {
            USBSerial.println("Playback started");
            // Show Now Playing screen for streams
            ui_nowplaying_show(name, audioPlayer.getVolume());
        } else {
            USBSerial.println("Failed to start playback");
        }
    }
}

void cb_radio_stop() {
    USBSerial.println("Radio stopped");
    audioPlayer.stop();
    ui_radio_reset_play_time();
    ui_nowplaying_hide();
}

void cb_radio_volume(int volume) {
    storage.saveVolume(volume);
    audioPlayer.setVolume(volume);
}

// AI Bot callbacks
void cb_ai_record_start() {
    USBSerial.println("[AI] Recording requested...");
    
    if (!aiService.startRecording()) {
        // Only log error, don't mess with UI
        USBSerial.println("[AI] Failed to start recording");
        // Reset UI to ready state
        ui_aibot_set_status(_(STR_AIBOT_TAP_TO_SPEAK));
    }
}

void cb_ai_record_stop() {
    // UPDATE UI IMMEDIATELY - before any processing!
    ui_aibot_set_status("Processing...");
    lv_timer_handler();  // Force UI refresh NOW
    delay(50);  // Visual feedback delay
    
    USBSerial.println("[AI] Recording stopped, analyzing...");
    aiService.stopRecording();
    
    // Check if file exists
    const char* recordedPath = aiService.getRecordedAudioPath();
    if (!SD.exists(recordedPath)) {
        USBSerial.println("[AI] ⚠️  Recording file not found");
        ui_aibot_add_system_message("Error: Recording not saved");
        ui_aibot_set_status("Error");
        return;
    }
    
    File f = SD.open(recordedPath, FILE_READ);
    if (!f) {
        USBSerial.println("[AI] ⚠️  Cannot open recording");
        ui_aibot_add_system_message("Error: Cannot open recording");
        ui_aibot_set_status("Error");
        return;
    }
    
    // Close file - analysis no longer needed
    f.close();
    
    // Skip playback - go directly to API processing
    USBSerial.println("\n=== Processing with AI APIs ===\n");
    ui_aibot_set_status("Transcribing...");
    lv_timer_handler();
    
    // Resume I2S for later TTS playback
    audioPlayer.disableRecordingMode();
    delay(100);
    
    // Process audio through AI APIs
    String transcription, aiResponse;
    if (aiService.processAudio(transcription, aiResponse)) {
        USBSerial.println("✓ AI processing successful");
        
        // 1. Add messages to UI
        ui_aibot_add_user_message(transcription.c_str());
        ui_aibot_add_ai_message(aiResponse.c_str());
        
        // 2. Force IMMEDIATE UI update - critical for user feedback!
        lv_refr_now(NULL);  // Force render NOW
        delay(100);  // Give time to actually render
        
        // 3. NOW play TTS - user has already seen the response
        const char* responsePath = aiService.getResponseAudioPath();
        if (SD.exists(responsePath)) {
            ui_aibot_set_status("Playing response...");
            lv_refr_now(NULL);
            
            USBSerial.println("[AI] Playing TTS response...");
            if (playPCMLocal(responsePath)) {
                USBSerial.println("✓ TTS playback complete");
            } else {
                USBSerial.println("⚠️  TTS playback failed");
            }
        }
        
        ui_aibot_set_status("Ready");
    } else {
        USBSerial.println("⚠️  AI processing failed");
        ui_aibot_add_system_message("Error: AI processing failed");
        ui_aibot_set_status("Error");
    }
    
    // Re-enable button AFTER all processing complete
    ui_aibot_enable_mic_button();
}

void cb_ai_service_change(AIServiceType service) {
    storage.saveAIService(service);
    USBSerial.printf("AI service changed to: %s\n", service == AI_OPENAI ? "OpenAI" : "Claude");
}

void cb_ai_cleanup() {
    aiService.cleanupAudioFiles();
}

// Info callbacks
void cb_wifi_setup() {
    USBSerial.println("Starting WiFi setup mode...");
    wifiManager.disconnect();
    wifiManager.startAPMode();
    ui_info_set_wifi(false, "192.168.4.1");
}

void cb_lang_change(LangId lang) {
    storage.saveLanguage(lang);
    USBSerial.printf("Language changed to: %s\n", lang == LANG_EN ? "EN" : "DE");
}

// =============================================================================
// NTP Time Sync
// =============================================================================

void sync_ntp_time() {
    if (wifiManager.isConnected() && !ntp_synced) {
        USBSerial.println("Syncing NTP time...");
        configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET_SEC, NTP_SERVER);

        // Wait for time to sync (max 5 seconds)
        struct tm timeinfo;
        for (int i = 0; i < 10; i++) {
            if (getLocalTime(&timeinfo)) {
                ntp_synced = true;
                USBSerial.printf("NTP synced: %02d:%02d %02d.%02d.%04d\n", 
                    timeinfo.tm_hour, timeinfo.tm_min,
                    timeinfo.tm_mday, timeinfo.tm_mon + 1, timeinfo.tm_year + 1900);
                break;
            }
            delay(500);
        }
    }
}

// =============================================================================
// Status Bar Update
// =============================================================================

void update_status_bar() {
    char time_str[6];
    char date_str[12];

    struct tm timeinfo;
    if (ntp_synced && getLocalTime(&timeinfo)) {
        // Use real NTP time
        snprintf(time_str, sizeof(time_str), "%02d:%02d", timeinfo.tm_hour, timeinfo.tm_min);
        snprintf(date_str, sizeof(date_str), "%02d.%02d.%04d",
                 timeinfo.tm_mday, timeinfo.tm_mon + 1, timeinfo.tm_year + 1900);
    } else {
        // Fallback to uptime
        unsigned long ms = millis();
        int hours = (ms / 3600000) % 24;
        int minutes = (ms / 60000) % 60;
        snprintf(time_str, sizeof(time_str), "%02d:%02d", hours, minutes);
        snprintf(date_str, sizeof(date_str), "--.--.----");
    }

    ui_status_bar_update(time_str, battery_percent, wifiManager.isConnected(), date_str);
    ui_clock_update(time_str);  // Update big clock on home screen
}

// =============================================================================
// PMU Interrupt Handler
// =============================================================================

void IRAM_ATTR pmu_irq_handler() {
    pmu_irq_flag = true;
}

// =============================================================================
// Brightness Control via BOOT Button
// =============================================================================

void handle_brightness_button() {
    static unsigned long last_press = 0;
    static bool last_state = HIGH;
    
    bool current_state = digitalRead(BOOT_BTN_PIN);
    
    // Button released
    if (current_state == HIGH && last_state == LOW) {
        if (millis() - last_press > 300) {  // 300ms debounce
            last_press = millis();
            
            USBSerial.println("[BTN] 🔘 BOOT button pressed!");
            
            // If display is off, always wake it up regardless of screen
            if (display_off) {
                USBSerial.println("[BTN] → Waking up display");
                brightness_level = 1;
                update_brightness();
                return;
            }
            
            // Check if on home screen
            extern bool ui_main_is_on_home_screen(void);
            bool on_home = ui_main_is_on_home_screen();
            
            USBSerial.printf("[BTN] Home screen check: %s\n", on_home ? "YES ✓" : "NO ✗");
            
            if (on_home) {
                USBSerial.println("[BTN] → Toggling display ON/OFF");
                brightness_level = (brightness_level + 1) % 2;  // Toggle 0<->1
                update_brightness();
            } else {
                USBSerial.println("[BTN] → Button press IGNORED (not on home screen)");
            }
        }
    }
    
    last_state = current_state;
}

// =============================================================================
// Power Management & Brightness Control
// =============================================================================

bool init_pmu() {
    if (pmu_initialized) return true;
    
    Wire.begin(I2C_SDA, I2C_SCL);
    Wire.setClock(400000);  // 400kHz for PMU
    
    if (!power.begin(Wire, AXP2101_SLAVE_ADDRESS, I2C_SDA, I2C_SCL)) {
        USBSerial.println("[PMU] AXP2101 init failed!");
        return false;
    }
    
    USBSerial.printf("[PMU] AXP2101 ID: 0x%x\n", power.getChipID());
    
    // Read current DC3 voltage (backlight) from board
    saved_dc3_voltage = power.getDC3Voltage();
    USBSerial.printf("[PMU] Current DC3 (backlight): %d mV\n", saved_dc3_voltage);
    
    // Configure power rails (based on example)
    power.setDC1Voltage(3300);  // Core power
    power.setDC2Voltage(1000);  // Reserved
    // Don't modify DC3 - keep existing backlight voltage
    power.setALDO1Voltage(3300);  // Peripherals
    
    power.enableDC1();
    power.enableDC3();  // Backlight
    power.enableALDO1();
    
    power.disableDC2();
    power.disableDC4();
    power.disableDC5();
    power.disableALDO2();
    power.disableALDO3();
    power.disableALDO4();
    power.disableBLDO1();
    power.disableBLDO2();
    power.disableCPUSLDO();
    power.disableDLDO1();
    power.disableDLDO2();
    
    // Configure battery & charging
    power.disableTSPinMeasure();  // No temp sensor
    power.enableBattDetection();
    power.enableVbusVoltageMeasure();
    power.enableBattVoltageMeasure();
    power.enableSystemVoltageMeasure();
    
    power.setChargerConstantCurr(XPOWERS_AXP2101_CHG_CUR_200MA);
    power.setChargeTargetVoltage(XPOWERS_AXP2101_CHG_VOL_4V1);
    power.setChargingLedMode(XPOWERS_CHG_LED_OFF);
    
    // NOTE: PMU IRQ pin is not wired on this board (-1)
    // We use polling in handle_pmu_events() instead
    // Power button uses default AXP2101 configuration
    
    pmu_initialized = true;
    USBSerial.println("[PMU] AXP2101 initialized");
    return true;
}

void update_brightness() {
    if (!pmu_initialized) {
        if (!init_pmu()) {
            USBSerial.println("[PMU] Update failed - PMU not initialized");
            return;
        }
    }
    
    if (brightness_level == 0) {
        // Level 0 = Display OFF
        power.setDC3Voltage(0);
        gfx->displayOff();
        display_off = true;
        USBSerial.println("[PMU] Brightness: OFF (Display sleeping)");
        USBSerial.println("[PMU] Touch screen to wake up or press BOOT button");
    } else {
        // Level 1 = Display ON with original brightness
        gfx->displayOn();
        power.setDC3Voltage(saved_dc3_voltage);
        display_off = false;
        USBSerial.printf("[PMU] Brightness: ON (%d mV)\n", saved_dc3_voltage);
    }
}

void handle_pmu_events() {
    if (!pmu_initialized) return;
    
    // Poll for PMU events (battery, USB)
    static unsigned long last_check = 0;
    if (millis() - last_check < 500) return;  // Check every 500ms
    last_check = millis();
    
    uint32_t status = power.getIrqStatus();
    
    if (power.isBatInsertIrq()) {
        USBSerial.println("[PMU] Battery inserted");
    }
    
    if (power.isBatRemoveIrq()) {
        USBSerial.println("[PMU] Battery removed");
    }
    
    if (power.isVbusInsertIrq()) {
        USBSerial.println("[PMU] USB power connected");
    }
    
    if (power.isVbusRemoveIrq()) {
        USBSerial.println("[PMU] USB power disconnected");
    }
    
    power.clearIrqStatus();
}

int get_battery_percent() {
    if (!pmu_initialized) return 100;
    
    if (power.isBatteryConnect()) {
        return power.getBatteryPercent();
    }
    return 100;  // No battery = always "full"
}

// =============================================================================
// Setup
// =============================================================================

void setup() {
    USBSerial.begin(115200);
    delay(100);  // Wait for USB serial to be ready
    USBSerial.println("\n=== SmartRadio Starting ===");

    // Initialize PMU first (controls power rails)
    USBSerial.println("[Setup] Initializing PMU...");
    if (!init_pmu()) {
        USBSerial.println("[Setup] Warning: PMU control not available");
    }

    // Initialize storage
    storage.begin();
    lang_set(storage.getLanguage());
    
    // Initialize BOOT button for brightness control
    pinMode(BOOT_BTN_PIN, INPUT_PULLUP);
    USBSerial.println("[Setup] BOOT button initialized for brightness control");

    // Initialize touch
    while (!CST816T->begin()) {
        USBSerial.println("Touch init failed, retrying...");
        delay(1000);
    }
    USBSerial.println("Touch initialized");

    CST816T->IIC_Write_Device_State(
        CST816T->Arduino_IIC_Touch::Device::TOUCH_DEVICE_INTERRUPT_MODE,
        CST816T->Arduino_IIC_Touch::Device_Mode::TOUCH_DEVICE_INTERRUPT_PERIODIC);

    // Initialize display
    gfx->begin();
    
    USBSerial.println("Display initialized");
    
    // Now set brightness after display is ready
    if (pmu_initialized) {
        update_brightness();
    }

    // Initialize audio player
    audioPlayer.begin();
    audioPlayer.setVolume(storage.getVolume());
    USBSerial.println("Audio initialized");

    // Initialize LVGL
    lv_init();

    uint32_t buf_size = LCD_WIDTH * LVGL_BUFFER_LINES;
    buf1 = (lv_color_t*)heap_caps_malloc(buf_size * sizeof(lv_color_t), MALLOC_CAP_DMA);
    buf2 = (lv_color_t*)heap_caps_malloc(buf_size * sizeof(lv_color_t), MALLOC_CAP_DMA);

    if (!buf1 || !buf2) {
        USBSerial.println("Failed to allocate display buffers!");
        return;
    }

    lv_disp_draw_buf_init(&draw_buf, buf1, buf2, buf_size);

    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = LCD_WIDTH;
    disp_drv.ver_res = LCD_HEIGHT;
    disp_drv.flush_cb = my_disp_flush;
    disp_drv.draw_buf = &draw_buf;
    lv_disp_drv_register(&disp_drv);

    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.read_cb = my_touchpad_read;
    lv_indev_drv_register(&indev_drv);

    const esp_timer_create_args_t tick_timer_args = {
        .callback = &lvgl_tick_cb,
        .name = "lvgl_tick"
    };
    esp_timer_handle_t tick_timer = NULL;
    esp_timer_create(&tick_timer_args, &tick_timer);
    esp_timer_start_periodic(tick_timer, LVGL_TICK_MS * 1000);

    USBSerial.println("LVGL initialized");

    // Create UI
    ui_main_init();

    // Set up callbacks
    ui_radio_set_callbacks(cb_radio_play, cb_radio_stop, cb_radio_volume);
    ui_aibot_set_callbacks(cb_ai_record_start, cb_ai_record_stop, cb_ai_service_change);
    ui_aibot_set_cleanup_callback(cb_ai_cleanup);  // Add cleanup callback
    ui_info_set_callbacks(cb_wifi_setup, cb_lang_change);

    // Now Playing screen callbacks
    ui_nowplaying_create();
    ui_nowplaying_set_callbacks(cb_nowplaying_stop, cb_nowplaying_volume);

    USBSerial.println("UI created");

    // Initialize SD card and load playlist
    if (storage.initSD()) {
        USBSerial.println("SD card initialized");
        int count = storage.loadPlaylist("/playlist.json");
        USBSerial.printf("Loaded %d radio stations\n", count);
        // Stations will be displayed when Radio app is opened
    } else {
        USBSerial.println("SD card not found");
    }

    // Connect to WiFi or start AP mode
    if (storage.hasWiFiCredentials()) {
        USBSerial.println("Connecting to WiFi...");
        if (wifiManager.connect()) {
            USBSerial.printf("Connected! IP: %s\n", wifiManager.getIP().c_str());
            // Sync time from NTP
            sync_ntp_time();
        } else {
            USBSerial.println("WiFi connection failed");
        }
    } else {
        USBSerial.println("No WiFi credentials, starting AP mode...");
        wifiManager.startAPMode();
        USBSerial.printf("AP started: %s\n", WIFI_AP_SSID);
    }

    // Initialize AI service LAST (after everything else works)
    USBSerial.println("[Setup] Initializing AI service...");
    try {
        aiService.begin();
        USBSerial.println("[Setup] AI service initialized successfully");
    } catch (...) {
        USBSerial.println("[Setup] ⚠️  AI service initialization failed (non-fatal)");
    }
    
    // Check API keys
    String openaiKey = storage.getOpenAIKey();
    String claudeKey = storage.getClaudeKey();
    if (openaiKey.length() == 0 && claudeKey.length() == 0) {
        USBSerial.println("⚠️  No AI API keys configured!");
        USBSerial.println("→  Go to Info app to add OpenAI/Claude keys");
    }

    // Load AI history into UI (only text-based for now)
    int historyCount = 0;
    try {
        historyCount = aiService.getHistoryCount();
        for (int i = 0; i < historyCount; i++) {
            ui_aibot_add_user_message(aiService.getHistoryUser(i).c_str());
            ui_aibot_add_ai_message(aiService.getHistoryAssistant(i).c_str());
        }
        USBSerial.printf("[Setup] Loaded %d AI history entries\n", historyCount);
    } catch (...) {
        USBSerial.println("[Setup] Could not load AI history");
    }

    update_status_bar();
    USBSerial.println("=== Setup Complete ===\n");
}

// =============================================================================
// Loop
// =============================================================================

void loop() {
    unsigned long now = millis();
    bool streaming = audioPlayer.isStreaming();

    // Handle BOOT button for brightness control
    handle_brightness_button();
    
    // Handle PMU events (battery, USB)
    handle_pmu_events();
    
    // Handle WiFi manager (AP mode webserver) - ALWAYS
    wifiManager.handle();

    if (streaming) {
        // STREAMING MODE: Minimal UI - just handle touch input
        if (now - last_lvgl_update >= 100) {  // 10 FPS
            last_lvgl_update = now;
            lv_timer_handler();
        }
    } else {
        // NORMAL MODE
        lv_timer_handler();
        
        if (now - last_status_update >= 1000) {
            last_status_update = now;
            battery_percent = get_battery_percent();  // Update from PMU
            update_status_bar();
        }
    }
    
    audioPlayer.loop();
    
    // Handle AI recording
    aiService.recordLoop();
    
    // Yield to other tasks (audio FreeRTOS tasks)
    yield();
}
