#ifndef STORAGE_H
#define STORAGE_H

#include <Preferences.h>
#include <SD.h>
#include <SPI.h>
#include <ArduinoJson.h>
#include "config.h"

// =============================================================================
// Storage Class - Handles Preferences and SD Card
// =============================================================================

class Storage {
public:
    // Preferences keys
    static constexpr const char* PREF_NAMESPACE = "smartradio";
    static constexpr const char* KEY_WIFI_SSID = "wifi_ssid";
    static constexpr const char* KEY_WIFI_PASS = "wifi_pass";
    static constexpr const char* KEY_OPENAI_KEY = "openai_key";
    static constexpr const char* KEY_CLAUDE_KEY = "claude_key";
    static constexpr const char* KEY_LANGUAGE = "language";
    static constexpr const char* KEY_VOLUME = "volume";
    static constexpr const char* KEY_AI_SERVICE = "ai_service";

    // Radio station structure
    struct RadioStation {
        int rank;
        char name[64];
        char stream_url[256];
        char website[128];
        char logo[256];
    };

private:
    Preferences prefs;
    bool sd_initialized = false;
    RadioStation* stations = nullptr;
    int station_count = 0;

public:
    // -------------------------------------------------------------------------
    // Initialization
    // -------------------------------------------------------------------------

    bool begin() {
        prefs.begin(PREF_NAMESPACE, false);
        return true;
    }

    bool initSD() {
        Serial.println("[SD] Initializing SD card...");
        Serial.printf("[SD] Pins: SCK=%d, MISO=%d, MOSI=%d, CS=%d\n", SD_SCK, SD_MISO, SD_MOSI, SD_CS);

        // Ensure LCD CS is high (deselected) before SD init
        pinMode(LCD_CS, OUTPUT);
        digitalWrite(LCD_CS, HIGH);

        // Ensure SD CS starts high
        pinMode(SD_CS, OUTPUT);
        digitalWrite(SD_CS, HIGH);

        // SD card uses shared SPI bus - must init with correct pins including MISO
        SPI.end();  // Reset any previous SPI config
        SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);

        // Try mounting with slower speed first
        if (!SD.begin(SD_CS, SPI, 4000000)) {  // 4MHz instead of default
            Serial.println("[SD] ERROR: Card mount failed!");
            Serial.println("[SD] Check: Is SD card inserted? Is it formatted FAT32?");
            sd_initialized = false;
            return false;
        }

        uint8_t cardType = SD.cardType();
        if (cardType == CARD_NONE) {
            Serial.println("[SD] ERROR: No SD card attached!");
            sd_initialized = false;
            return false;
        }

        Serial.print("[SD] Card type: ");
        if (cardType == CARD_MMC) Serial.println("MMC");
        else if (cardType == CARD_SD) Serial.println("SDSC");
        else if (cardType == CARD_SDHC) Serial.println("SDHC");
        else Serial.println("UNKNOWN");

        uint64_t cardSize = SD.cardSize() / (1024 * 1024);
        Serial.printf("[SD] Card size: %lluMB\n", cardSize);

        sd_initialized = true;
        return true;
    }

    bool isSDReady() {
        return sd_initialized;
    }

    // -------------------------------------------------------------------------
    // WiFi Credentials
    // -------------------------------------------------------------------------

    void saveWiFiCredentials(const char* ssid, const char* password) {
        prefs.putString(KEY_WIFI_SSID, ssid);
        prefs.putString(KEY_WIFI_PASS, password);
    }

    String getWiFiSSID() {
        return prefs.getString(KEY_WIFI_SSID, "");
    }

    String getWiFiPassword() {
        return prefs.getString(KEY_WIFI_PASS, "");
    }

    bool hasWiFiCredentials() {
        return prefs.getString(KEY_WIFI_SSID, "").length() > 0;
    }

    // -------------------------------------------------------------------------
    // API Keys
    // -------------------------------------------------------------------------

    void saveOpenAIKey(const char* key) {
        prefs.putString(KEY_OPENAI_KEY, key);
    }

    String getOpenAIKey() {
        return prefs.getString(KEY_OPENAI_KEY, "");
    }

    void saveClaudeKey(const char* key) {
        prefs.putString(KEY_CLAUDE_KEY, key);
    }

    String getClaudeKey() {
        return prefs.getString(KEY_CLAUDE_KEY, "");
    }

    // -------------------------------------------------------------------------
    // Settings
    // -------------------------------------------------------------------------

    void saveLanguage(LangId lang) {
        prefs.putUChar(KEY_LANGUAGE, (uint8_t)lang);
    }

    LangId getLanguage() {
        return (LangId)prefs.getUChar(KEY_LANGUAGE, LANG_EN);
    }

    void saveVolume(int volume) {
        prefs.putUChar(KEY_VOLUME, (uint8_t)volume);
    }

    int getVolume() {
        return prefs.getUChar(KEY_VOLUME, 70);
    }

    void saveAIService(AIServiceType service) {
        prefs.putInt("ai_service", (int)service);
    }

    AIServiceType getAIService() {
        return (AIServiceType)prefs.getInt("ai_service", AI_OPENAI);
    }

    // -------------------------------------------------------------------------
    // Radio Playlist (from SD card)
    // -------------------------------------------------------------------------

    int loadPlaylist(const char* path = "/playlist.json") {
        Serial.printf("[SD] loadPlaylist: %s\n", path);

        if (!sd_initialized) {
            Serial.println("[SD] ERROR: SD not initialized");
            return 0;
        }

        // Clear existing stations
        if (stations) {
            delete[] stations;
            stations = nullptr;
            station_count = 0;
        }

        File file = SD.open(path);
        if (!file) {
            Serial.printf("[SD] ERROR: Cannot open %s\n", path);
            // List root directory for debugging
            File root = SD.open("/");
            if (root) {
                Serial.println("[SD] Files in root:");
                File entry = root.openNextFile();
                while (entry) {
                    Serial.printf("  - %s (%d bytes)\n", entry.name(), entry.size());
                    entry = root.openNextFile();
                }
                root.close();
            }
            return 0;
        }

        Serial.printf("[SD] File opened, size: %d bytes\n", file.size());

        // Parse JSON
        StaticJsonDocument<8192> doc;
        DeserializationError error = deserializeJson(doc, file);
        file.close();

        if (error) {
            Serial.printf("[SD] JSON parse error: %s\n", error.c_str());
            return 0;
        }

        Serial.println("[SD] JSON parsed successfully");

        JsonArray arr = doc["stations"].as<JsonArray>();
        station_count = arr.size();

        Serial.printf("[SD] Found %d stations\n", station_count);

        if (station_count == 0) {
            Serial.println("[SD] ERROR: No stations in playlist");
            return 0;
        }

        stations = new RadioStation[station_count];

        int i = 0;
        for (JsonObject station : arr) {
            stations[i].rank = station["rank"] | (i + 1);
            strlcpy(stations[i].name, station["name"] | "Unknown", sizeof(stations[i].name));
            strlcpy(stations[i].stream_url, station["stream_url"] | "", sizeof(stations[i].stream_url));
            strlcpy(stations[i].website, station["website"] | "", sizeof(stations[i].website));
            strlcpy(stations[i].logo, station["logo"] | "", sizeof(stations[i].logo));
            Serial.printf("[SD] Station %d: %s\n", i + 1, stations[i].name);
            i++;
        }

        Serial.println("[SD] Playlist loaded successfully");
        return station_count;
    }

    int getStationCount() {
        return station_count;
    }

    RadioStation* getStation(int index) {
        if (index >= 0 && index < station_count) {
            return &stations[index];
        }
        return nullptr;
    }

    const char* getStationName(int index) {
        RadioStation* s = getStation(index);
        return s ? s->name : nullptr;
    }

    const char* getStationURL(int index) {
        RadioStation* s = getStation(index);
        return s ? s->stream_url : nullptr;
    }

    // -------------------------------------------------------------------------
    // Cleanup
    // -------------------------------------------------------------------------

    void end() {
        prefs.end();
        if (stations) {
            delete[] stations;
            stations = nullptr;
        }
        if (sd_initialized) {
            SD.end();
        }
    }
};

// Global storage instance
Storage storage;

#endif // STORAGE_H
