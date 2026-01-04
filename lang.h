#ifndef LANG_H
#define LANG_H

#include "config.h"

// =============================================================================
// Language String IDs
// =============================================================================

enum LangStringId {
    // App names
    STR_APP_RADIO,
    STR_APP_AIBOT,
    STR_APP_CALC,
    STR_APP_INFO,

    // Radio screen
    STR_RADIO_TITLE,
    STR_RADIO_LOADING,
    STR_RADIO_NO_STATIONS,
    STR_RADIO_NOW_PLAYING,
    STR_RADIO_STOPPED,

    // AI Bot screen
    STR_AIBOT_TITLE,
    STR_AIBOT_TAP_TO_SPEAK,
    STR_AIBOT_LISTENING,
    STR_AIBOT_THINKING,
    STR_AIBOT_SELECT_SERVICE,

    // Calculator screen
    STR_CALC_TITLE,
    STR_CALC_CLEAR,
    STR_CALC_ERROR,

    // Info screen
    STR_INFO_TITLE,
    STR_INFO_DEVICE,
    STR_INFO_WIFI_STATUS,
    STR_INFO_CONNECTED,
    STR_INFO_DISCONNECTED,
    STR_INFO_IP_ADDRESS,
    STR_INFO_BATTERY,
    STR_INFO_LANGUAGE,
    STR_INFO_API_KEYS,
    STR_INFO_WIFI_SETUP,
    STR_INFO_VERSION,

    // WiFi setup
    STR_WIFI_TITLE,
    STR_WIFI_SSID,
    STR_WIFI_PASSWORD,
    STR_WIFI_CONNECT,
    STR_WIFI_CONNECTING,
    STR_WIFI_FAILED,
    STR_WIFI_AP_MODE,
    STR_WIFI_AP_INSTRUCTIONS,

    // Common
    STR_OK,
    STR_CANCEL,
    STR_SAVE,
    STR_BACK,
    STR_ERROR,
    STR_SUCCESS,
    STR_LOADING,

    STR_COUNT  // Total number of strings
};

// =============================================================================
// English Strings
// =============================================================================

static const char* strings_en[] = {
    // App names
    "Radio",
    "AI Bot",
    "Calc",
    "Info",

    // Radio screen
    "Internet Radio",
    "Loading...",
    "No stations",
    "Now playing",
    "Stopped",

    // AI Bot screen
    "AI Assistant",
    "Tap to speak",
    "Recording...",
    "Processing...",
    "Select AI Service",

    // Calculator screen
    "Calculator",
    "C",
    "Error",

    // Info screen
    "Settings",
    "Device Info",
    "WiFi Status",
    "Connected",
    "Disconnected",
    "IP Address",
    "Battery",
    "Language",
    "API Keys",
    "WiFi Setup",
    "Version",

    // WiFi setup
    "WiFi Setup",
    "Network Name",
    "Password",
    "Connect",
    "Connecting...",
    "Connection failed",
    "Setup Mode",
    "Connect to SmartRadio-Setup\nand open 192.168.4.1",

    // Common
    "OK",
    "Cancel",
    "Save",
    "Back",
    "Error",
    "Success",
    "Loading..."
};

// =============================================================================
// German Strings
// =============================================================================

static const char* strings_de[] = {
    // App names
    "Radio",
    "KI Bot",
    "Rechner",
    "Info",

    // Radio screen
    "Internetradio",
    "Laden...",
    "Keine Sender",
    "Jetzt spielt",
    "Gestoppt",

    // AI Bot screen
    "KI Assistent",
    "Antippen zum Sprechen",
    "Wird aufgenommen",  // Fixed: No umlauts
    "Verarbeitung...",
    "KI-Dienst waehlen",

    // Calculator screen
    "Taschenrechner",
    "C",
    "Fehler",

    // Info screen
    "Einstellungen",
    "Geraeteinfo",
    "WLAN-Status",
    "Verbunden",
    "Getrennt",
    "IP-Adresse",
    "Akku",
    "Sprache",
    "API-Schluessel",
    "WLAN-Setup",
    "Version",

    // WiFi setup
    "WLAN-Setup",
    "Netzwerkname",
    "Passwort",
    "Verbinden",
    "Verbinde...",
    "Verbindung fehlgeschlagen",
    "Setup-Modus",
    "Mit SmartRadio-Setup\nverbinden, 192.168.4.1 oeffnen",

    // Common
    "OK",
    "Abbrechen",
    "Speichern",
    "Zurueck",
    "Fehler",
    "Erfolg",
    "Laden..."
};

// =============================================================================
// Language System
// =============================================================================

static LangId current_lang = LANG_EN;

static void lang_set(LangId lang) {
    current_lang = lang;
}

static LangId lang_get(void) {
    return current_lang;
}

static const char* lang_str(LangStringId id) {
    if (id >= STR_COUNT) return "???";

    switch (current_lang) {
        case LANG_DE:
            return strings_de[id];
        case LANG_EN:
        default:
            return strings_en[id];
    }
}

// Shorthand macro
#define _(id) lang_str(id)

#endif // LANG_H
