#ifndef UI_INFO_H
#define UI_INFO_H

#include <lvgl.h>
#include "config.h"
#include "ui_styles.h"
#include "lang.h"

// =============================================================================
// Info UI Objects
// =============================================================================

static lv_obj_t* info_wifi_status = NULL;
static lv_obj_t* info_ip_address = NULL;
static lv_obj_t* info_battery = NULL;
static lv_obj_t* info_lang_btn = NULL;
static lv_obj_t* info_openai_input = NULL;
static lv_obj_t* info_claude_input = NULL;

// Callbacks
typedef void (*info_wifi_setup_cb_t)(void);
typedef void (*info_lang_change_cb_t)(LangId lang);

static info_wifi_setup_cb_t on_wifi_setup = NULL;
static info_lang_change_cb_t on_lang_change = NULL;

// =============================================================================
// QR Code Popup - MUST BE BEFORE info_wifi_btn_cb
// =============================================================================

static lv_obj_t* qr_popup = NULL;

static void qr_popup_close_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        if (qr_popup) {
            lv_obj_del(qr_popup);
            qr_popup = NULL;
        }
    }
}

static void qr_popup_cancel_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        extern WiFiManager wifiManager;
        wifiManager.stopAPMode();
        
        // Close popup
        if (qr_popup) {
            lv_obj_del(qr_popup);
            qr_popup = NULL;
        }
        
        Serial.println("[Info] AP mode cancelled by user");
        
        // Update UI with new WiFi status after reconnection attempt
        // Give WiFi time to reconnect
        delay(1000);
        
        extern void ui_info_set_wifi(bool connected, const char* ip);
        ui_info_set_wifi(
            wifiManager.isConnected(),
            wifiManager.isConnected() ? wifiManager.getIP().c_str() : "---"
        );
    }
}

static void show_qr_code_popup(const char* url) {
    if (qr_popup) return;

    qr_popup = lv_obj_create(lv_scr_act());
    lv_obj_set_size(qr_popup, LCD_WIDTH, LCD_HEIGHT);
    lv_obj_set_style_bg_color(qr_popup, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(qr_popup, LV_OPA_90, 0);
    lv_obj_set_style_border_width(qr_popup, 0, 0);
    lv_obj_clear_flag(qr_popup, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* card = lv_obj_create(qr_popup);
    lv_obj_set_size(card, 220, 240);
    lv_obj_center(card);
    lv_obj_set_style_bg_color(card, COLOR_BG_CARD, 0);
    lv_obj_set_style_radius(card, 12, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* title = lv_label_create(card);
    lv_label_set_text(title, "WiFi Setup");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 10);
    lv_obj_set_style_text_color(title, COLOR_TEXT_PRIMARY, 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_18, 0);

    // QR Code - WiFi connection format
    lv_obj_t* qr = lv_qrcode_create(card, 140, lv_color_black(), lv_color_white());
    lv_obj_align(qr, LV_ALIGN_CENTER, 0, 0);
    lv_qrcode_update(qr, url, strlen(url));

    lv_obj_t* info = lv_label_create(card);
    lv_label_set_text(info, "Scan to connect");  // Changed text
    lv_obj_align(info, LV_ALIGN_BOTTOM_MID, 0, -75);
    lv_obj_set_style_text_color(info, COLOR_TEXT_SECONDARY, 0);
    lv_obj_set_style_text_font(info, &lv_font_montserrat_12, 0);

    lv_obj_t* status = lv_label_create(card);
    lv_label_set_text(status, "AP: SmartRadio-Setup");  // Show AP name
    lv_obj_align(status, LV_ALIGN_BOTTOM_MID, 0, -55);
    lv_obj_set_style_text_color(status, COLOR_SUCCESS, 0);
    lv_obj_set_style_text_font(status, &lv_font_montserrat_12, 0);

    // Button container
    lv_obj_t* btn_cont = lv_obj_create(card);
    lv_obj_set_size(btn_cont, 180, 35);
    lv_obj_align(btn_cont, LV_ALIGN_BOTTOM_MID, 0, -5);
    lv_obj_set_style_bg_opa(btn_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btn_cont, 0, 0);
    lv_obj_set_style_pad_all(btn_cont, 0, 0);
    lv_obj_set_flex_flow(btn_cont, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn_cont, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(btn_cont, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* cancel_btn = lv_btn_create(btn_cont);
    lv_obj_set_size(cancel_btn, 85, 30);
    lv_obj_set_style_bg_color(cancel_btn, COLOR_ERROR, 0);
    lv_obj_add_event_cb(cancel_btn, qr_popup_cancel_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t* cancel_lbl = lv_label_create(cancel_btn);
    lv_label_set_text(cancel_lbl, "Cancel");
    lv_obj_center(cancel_lbl);

    lv_obj_t* close_btn = lv_btn_create(btn_cont);
    lv_obj_set_size(close_btn, 85, 30);
    lv_obj_set_style_bg_color(close_btn, COLOR_PRIMARY, 0);
    lv_obj_add_event_cb(close_btn, qr_popup_close_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t* close_lbl = lv_label_create(close_btn);
    lv_label_set_text(close_lbl, "Close");
    lv_obj_center(close_lbl);
}

// =============================================================================
// Event Callbacks - NOW show_qr_code_popup is defined
// =============================================================================

static void info_wifi_btn_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        if (on_wifi_setup) {
            on_wifi_setup();
            
            // Create WiFi QR code format: WIFI:T:nopass;S:SSID;P:password;;
            // T: Security type (WPA, WEP, nopass)
            // S: SSID
            // P: Password (empty for open network)
            String qr_wifi = "WIFI:T:nopass;S:SmartRadio-Setup;P:;;";
            show_qr_code_popup(qr_wifi.c_str());
        }
    }
}

static void info_lang_btn_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        // Toggle language
        LangId new_lang = (lang_get() == LANG_EN) ? LANG_DE : LANG_EN;
        lang_set(new_lang);

        // Update button text
        lv_obj_t* btn = lv_event_get_target(e);
        lv_obj_t* label = lv_obj_get_child(btn, 0);
        if (label) {
            lv_label_set_text(label, new_lang == LANG_EN ? "EN" : "DE");
        }

        if (on_lang_change) on_lang_change(new_lang);
    }
}

static void info_back_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        extern void ui_main_back_to_home(void);
        ui_main_back_to_home();
    }
}

// =============================================================================
// Info UI Creation
// =============================================================================

static lv_obj_t* info_create_row(lv_obj_t* parent, const char* label_text, const char* value_text) {
    lv_obj_t* row = lv_obj_create(parent);
    lv_obj_set_size(row, 200, 30);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* lbl = lv_label_create(row);
    lv_label_set_text(lbl, label_text);
    lv_obj_align(lbl, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_text_color(lbl, COLOR_TEXT_SECONDARY, 0);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);

    lv_obj_t* val = lv_label_create(row);
    lv_label_set_text(val, value_text);
    lv_obj_align(val, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_text_color(val, COLOR_TEXT_PRIMARY, 0);
    lv_obj_set_style_text_font(val, &lv_font_montserrat_12, 0);

    return val;  // Return value label for updates
}

void ui_info_create(lv_obj_t* parent) {
    // Create standard header with back button
    lv_obj_t* content = ui_create_app_header(parent, _(STR_INFO_TITLE), info_back_cb);
    
    // Make content scrollable for all settings
    lv_obj_set_scroll_dir(content, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_pad_all(content, 10, 0);

    // Main content container
    lv_obj_t* scroll_content = lv_obj_create(content);
    lv_obj_set_size(scroll_content, 220, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(scroll_content, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(scroll_content, 0, 0);
    lv_obj_set_flex_flow(scroll_content, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(scroll_content, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(scroll_content, 8, 0);
    lv_obj_clear_flag(scroll_content, LV_OBJ_FLAG_SCROLLABLE);

    // Info rows (no section header)
    info_create_row(scroll_content, _(STR_INFO_VERSION), "1.5");
    info_wifi_status = info_create_row(scroll_content, _(STR_INFO_WIFI_STATUS), _(STR_INFO_DISCONNECTED));
    info_ip_address = info_create_row(scroll_content, _(STR_INFO_IP_ADDRESS), "---");
    info_battery = info_create_row(scroll_content, _(STR_INFO_BATTERY), "100%");

    // Separator
    lv_obj_t* sep = lv_obj_create(scroll_content);
    lv_obj_set_size(sep, 180, 1);
    lv_obj_set_style_bg_color(sep, COLOR_TEXT_DISABLED, 0);

    // Language row with button
    lv_obj_t* lang_row = lv_obj_create(scroll_content);
    lv_obj_set_size(lang_row, 200, 35);
    lv_obj_set_style_bg_opa(lang_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(lang_row, 0, 0);
    lv_obj_clear_flag(lang_row, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* lang_lbl = lv_label_create(lang_row);
    lv_label_set_text(lang_lbl, _(STR_INFO_LANGUAGE));
    lv_obj_align(lang_lbl, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_text_color(lang_lbl, COLOR_TEXT_SECONDARY, 0);
    lv_obj_set_style_text_font(lang_lbl, &lv_font_montserrat_12, 0);

    info_lang_btn = lv_btn_create(lang_row);
    lv_obj_set_size(info_lang_btn, 50, 28);
    lv_obj_align(info_lang_btn, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(info_lang_btn, COLOR_BG_INPUT, 0);
    lv_obj_set_style_radius(info_lang_btn, 6, 0);
    lv_obj_add_event_cb(info_lang_btn, info_lang_btn_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t* lang_val = lv_label_create(info_lang_btn);
    lv_label_set_text(lang_val, lang_get() == LANG_EN ? "EN" : "DE");
    lv_obj_center(lang_val);
    lv_obj_set_style_text_font(lang_val, &lv_font_montserrat_12, 0);

    // WiFi Setup button
    lv_obj_t* wifi_btn = lv_btn_create(scroll_content);
    lv_obj_set_size(wifi_btn, 180, 35);
    lv_obj_add_style(wifi_btn, &style_btn, 0);
    lv_obj_add_event_cb(wifi_btn, info_wifi_btn_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t* wifi_lbl = lv_label_create(wifi_btn);
    lv_label_set_text(wifi_lbl, _(STR_INFO_WIFI_SETUP));
    lv_obj_center(wifi_lbl);

    // Separator
    lv_obj_t* sep2 = lv_obj_create(scroll_content);
    lv_obj_set_size(sep2, 180, 1);
    lv_obj_set_style_bg_color(sep2, COLOR_TEXT_DISABLED, 0);

    // API Keys section - Just status, no inputs
    lv_obj_t* api_section = lv_label_create(scroll_content);
    lv_label_set_text(api_section, "API Keys");
    lv_obj_set_style_text_color(api_section, COLOR_PRIMARY, 0);
    lv_obj_set_style_text_font(api_section, &lv_font_montserrat_14, 0);

    // OpenAI Key status
    String openaiKey = storage.getOpenAIKey();
    const char* openai_status = (openaiKey.length() > 0) ? "Configured" : "Not configured";
    lv_color_t openai_color = (openaiKey.length() > 0) ? COLOR_SUCCESS : COLOR_ERROR;
    lv_obj_t* openai_val = info_create_row(scroll_content, "OpenAI:", openai_status);
    lv_obj_set_style_text_color(openai_val, openai_color, 0);

    // Claude Key status
    String claudeKey = storage.getClaudeKey();
    const char* claude_status = (claudeKey.length() > 0) ? "Configured" : "Not configured";
    lv_color_t claude_color = (claudeKey.length() > 0) ? COLOR_SUCCESS : COLOR_ERROR;
    lv_obj_t* claude_val = info_create_row(scroll_content, "Claude:", claude_status);
    lv_obj_set_style_text_color(claude_val, claude_color, 0);

    // Info hint
    lv_obj_t* hint = lv_label_create(scroll_content);
    lv_label_set_text(hint, "Configure keys via\nWiFi Setup webpage");
    lv_obj_set_style_text_color(hint, COLOR_TEXT_DISABLED, 0);
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
}

// =============================================================================
// Info UI Update Functions
// =============================================================================

void ui_info_set_wifi(bool connected, const char* ip) {
    if (info_wifi_status) {
        lv_label_set_text(info_wifi_status, connected ? _(STR_INFO_CONNECTED) : _(STR_INFO_DISCONNECTED));
        lv_obj_set_style_text_color(info_wifi_status, connected ? COLOR_SUCCESS : COLOR_ERROR, 0);
    }
    if (info_ip_address && ip) {
        lv_label_set_text(info_ip_address, ip);
    }
}

void ui_info_set_battery(int percent) {
    if (info_battery) {
        lv_label_set_text_fmt(info_battery, "%d%%", percent);
    }
}

void ui_info_set_callbacks(info_wifi_setup_cb_t wifi_cb, info_lang_change_cb_t lang_cb) {
    on_wifi_setup = wifi_cb;
    on_lang_change = lang_cb;
}

#endif // UI_INFO_H
