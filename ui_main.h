#ifndef UI_MAIN_H
#define UI_MAIN_H

#include <lvgl.h>
#include "config.h"
#include "ui_styles.h"
#include "lang.h"

// =============================================================================
// UI Objects (global for navigation)
// =============================================================================

lv_obj_t* tileview = NULL;
lv_obj_t* tiles[APP_COUNT];
static lv_obj_t* status_bar = NULL;
static lv_obj_t* lbl_time = NULL;
static lv_obj_t* lbl_battery = NULL;
static lv_obj_t* lbl_wifi = NULL;
static lv_obj_t* lbl_big_clock = NULL;
static lv_obj_t* lbl_date = NULL;

// =============================================================================
// Status Bar
// =============================================================================

static void ui_status_bar_create(lv_obj_t* parent) {
    status_bar = lv_obj_create(parent);
    lv_obj_set_size(status_bar, LCD_WIDTH, 24);
    lv_obj_align(status_bar, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_add_style(status_bar, &style_status_bar, 0);
    lv_obj_clear_flag(status_bar, LV_OBJ_FLAG_SCROLLABLE);

    // WiFi icon
    lbl_wifi = lv_label_create(status_bar);
    lv_label_set_text(lbl_wifi, ICON_WIFI);
    lv_obj_align(lbl_wifi, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_text_color(lbl_wifi, COLOR_TEXT_SECONDARY, 0);
    lv_obj_set_style_text_font(lbl_wifi, &lv_font_montserrat_14, 0);

    // Time
    lbl_time = lv_label_create(status_bar);
    lv_label_set_text(lbl_time, "12:00");
    lv_obj_align(lbl_time, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_text_color(lbl_time, COLOR_TEXT_PRIMARY, 0);
    lv_obj_set_style_text_font(lbl_time, &lv_font_montserrat_14, 0);

    // Battery
    lbl_battery = lv_label_create(status_bar);
    lv_label_set_text(lbl_battery, "100%");
    lv_obj_align(lbl_battery, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_text_color(lbl_battery, COLOR_TEXT_PRIMARY, 0);
    lv_obj_set_style_text_font(lbl_battery, &lv_font_montserrat_12, 0);
}

static void ui_status_bar_update(const char* time, int battery, bool wifi_connected, const char* date) {
    if (lbl_time) lv_label_set_text(lbl_time, time);
    if (lbl_battery) lv_label_set_text_fmt(lbl_battery, "%d%%", battery);
    if (lbl_wifi) {
        lv_obj_set_style_text_color(lbl_wifi,
            wifi_connected ? COLOR_SUCCESS : COLOR_TEXT_DISABLED, 0);
    }
    
    // Update existing date label on clock tile
    if (lbl_date) {
        lv_label_set_text(lbl_date, date);
    }
}

// =============================================================================
// App Navigation
// =============================================================================

static lv_obj_t* menu_container = NULL;
static lv_obj_t* app_container = NULL;

// Check if we're on the home screen (clock tile)
bool ui_main_is_on_home_screen(void) {
    // We're on home screen if:
    // 1. Tileview is visible (not hidden)
    // 2. No app_container exists
    // 3. Currently on tile 0 (clock)
    if (!tileview) return false;
    if (lv_obj_has_flag(tileview, LV_OBJ_FLAG_HIDDEN)) return false;
    if (app_container != NULL) return false;
    
    // Check if we're on tile 0 (clock)
    lv_obj_t* active = lv_tileview_get_tile_act(tileview);
    return (active == tiles[0]);
}

static void show_menu(void);  // Forward declaration

static void close_app_cb(lv_event_t* e) {
    // Delete app content, show menu again
    if (app_container) {
        lv_obj_del(app_container);
        app_container = NULL;
    }
    // Show tileview and menu again
    if (tileview) {
        lv_obj_clear_flag(tileview, LV_OBJ_FLAG_HIDDEN);
    }
    if (menu_container) {
        lv_obj_clear_flag(menu_container, LV_OBJ_FLAG_HIDDEN);
    }
}

void ui_main_back_to_home(void) {
    // Same as close_app_cb but callable from anywhere
    if (app_container) {
        lv_obj_del(app_container);
        app_container = NULL;
    }
    if (tileview) {
        lv_obj_clear_flag(tileview, LV_OBJ_FLAG_HIDDEN);
    }
    if (menu_container) {
        lv_obj_clear_flag(menu_container, LV_OBJ_FLAG_HIDDEN);
    }
}

static void app_btn_event_cb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        int app_id = (int)(intptr_t)lv_event_get_user_data(e);

        // Hide menu and tileview for full screen app
        if (menu_container) {
            lv_obj_add_flag(menu_container, LV_OBJ_FLAG_HIDDEN);
        }
        if (tileview) {
            lv_obj_add_flag(tileview, LV_OBJ_FLAG_HIDDEN);
        }

        // Create fullscreen app container directly on screen (below status bar)
        app_container = lv_obj_create(lv_scr_act());
        lv_obj_set_size(app_container, LCD_WIDTH, LCD_HEIGHT - 24);
        lv_obj_set_pos(app_container, 0, 24);
        lv_obj_set_style_bg_color(app_container, COLOR_BG_DARK, 0);
        lv_obj_set_style_border_width(app_container, 0, 0);
        lv_obj_set_style_radius(app_container, 0, 0);
        lv_obj_set_style_pad_all(app_container, 0, 0);
        lv_obj_clear_flag(app_container, LV_OBJ_FLAG_SCROLLABLE);

        // App content - fullscreen (no reserved space at top)
        lv_obj_t* content = lv_obj_create(app_container);
        lv_obj_set_size(content, LCD_WIDTH, LCD_HEIGHT - 24);  // Changed from LCD_HEIGHT - 24 - 32
        lv_obj_set_pos(content, 0, 0);  // Changed from 0, 32
        lv_obj_set_style_bg_color(content, COLOR_BG_DARK, 0);
        lv_obj_set_style_border_width(content, 0, 0);
        lv_obj_set_style_radius(content, 0, 0);
        lv_obj_set_style_pad_all(content, 0, 0);  // Changed from 4 to 0
        lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLLABLE);

        // Create the appropriate app
        switch(app_id) {
            case APP_RADIO:
                ui_radio_create(content);
                {
                    int count = storage.getStationCount();
                    Serial.printf("[UI] Loading %d stations into radio UI\n", count);
                    for (int i = 0; i < count; i++) {
                        const char* name = storage.getStationName(i);
                        if (name) {
                            ui_radio_add_station(i, name);
                        }
                    }
                }
                break;
            case APP_AIBOT:
                ui_aibot_create(content);
                break;
            case APP_CALC:
                ui_calc_create(content);
                break;
            case APP_INFO:
                ui_info_create(content);
                ui_info_set_wifi(wifiManager.isConnected(),
                    wifiManager.isConnected() ? wifiManager.getIP().c_str() :
                    (wifiManager.isAPMode() ? "192.168.4.1 (AP)" : "---"));
                break;
        }
    }
}

static lv_obj_t* create_app_icon(lv_obj_t* parent, const char* icon, const char* label,
                                  lv_color_t color, int app_id) {
    // Container for icon + label
    lv_obj_t* cont = lv_obj_create(parent);
    lv_obj_set_size(cont, 90, 90);
    lv_obj_set_style_bg_opa(cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(cont, 0, 0);
    lv_obj_set_style_pad_all(cont, 0, 0);
    lv_obj_clear_flag(cont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_flex_flow(cont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(cont, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    // Icon button
    lv_obj_t* btn = lv_btn_create(cont);
    lv_obj_set_size(btn, 60, 60);
    lv_obj_add_style(btn, &style_icon_btn, 0);
    lv_obj_set_style_bg_color(btn, color, 0);
    lv_obj_set_style_shadow_color(btn, color, 0);
    lv_obj_add_event_cb(btn, app_btn_event_cb, LV_EVENT_CLICKED, (void*)(intptr_t)app_id);

    lv_obj_t* icon_label = lv_label_create(btn);
    lv_label_set_text(icon_label, icon);
    lv_obj_center(icon_label);
    lv_obj_set_style_text_font(icon_label, &lv_font_montserrat_24, 0);

    // App name label
    lv_obj_t* name_label = lv_label_create(cont);
    lv_label_set_text(name_label, label);
    lv_obj_set_style_text_color(name_label, COLOR_TEXT_SECONDARY, 0);
    lv_obj_set_style_text_font(name_label, &lv_font_montserrat_12, 0);

    return cont;
}

static void ui_clock_create(lv_obj_t* parent) {
    // Big clock in center
    lbl_big_clock = lv_label_create(parent);
    lv_label_set_text(lbl_big_clock, "12:00");
    lv_obj_set_style_text_color(lbl_big_clock, lv_color_white(), 0);
    lv_obj_set_style_text_font(lbl_big_clock, &lv_font_montserrat_28, 0);
    lv_obj_align(lbl_big_clock, LV_ALIGN_CENTER, 0, -20);

    // Date below
    lbl_date = lv_label_create(parent);
    lv_label_set_text(lbl_date, "01.01.2026");
    lv_obj_set_style_text_color(lbl_date, COLOR_TEXT_SECONDARY, 0);
    lv_obj_set_style_text_font(lbl_date, &lv_font_montserrat_14, 0);
    lv_obj_align(lbl_date, LV_ALIGN_CENTER, 0, 20);

    // Swipe hint
    lv_obj_t* hint = lv_label_create(parent);
    lv_label_set_text(hint, LV_SYMBOL_RIGHT);
    lv_obj_set_style_text_color(hint, COLOR_TEXT_DISABLED, 0);
    lv_obj_align(hint, LV_ALIGN_RIGHT_MID, -10, 0);
}

static void ui_clock_update(const char* time_str) {
    if (lbl_big_clock) {
        lv_label_set_text(lbl_big_clock, time_str);
    }
}

static void ui_menu_create(lv_obj_t* parent) {
    // Menu container (so we can hide/show it)
    menu_container = lv_obj_create(parent);
    lv_obj_set_size(menu_container, LCD_WIDTH, LCD_HEIGHT - 24);
    lv_obj_set_pos(menu_container, 0, 0);
    lv_obj_set_style_bg_opa(menu_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(menu_container, 0, 0);
    lv_obj_clear_flag(menu_container, LV_OBJ_FLAG_SCROLLABLE);

    // App grid container
    lv_obj_t* grid = lv_obj_create(menu_container);
    lv_obj_set_size(grid, 200, 200);
    lv_obj_align(grid, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_opa(grid, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(grid, 0, 0);
    lv_obj_set_style_pad_all(grid, 5, 0);
    lv_obj_clear_flag(grid, LV_OBJ_FLAG_SCROLLABLE);

    // 2x2 grid layout
    lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(grid, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER);

    // Create app icons
    create_app_icon(grid, ICON_RADIO, _(STR_APP_RADIO), COLOR_RADIO_ICON, APP_RADIO);
    create_app_icon(grid, ICON_AIBOT, _(STR_APP_AIBOT), COLOR_AIBOT_ICON, APP_AIBOT);
    create_app_icon(grid, ICON_CALC, _(STR_APP_CALC), COLOR_CALC_ICON, APP_CALC);
    create_app_icon(grid, ICON_INFO, _(STR_APP_INFO), COLOR_INFO_ICON, APP_INFO);
}

// =============================================================================
// Tile Change Callback
// =============================================================================

static void tileview_event_cb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_VALUE_CHANGED) {
        lv_obj_t* tv = lv_event_get_target(e);
        lv_obj_t* active = lv_tileview_get_tile_act(tv);

        // Update page indicator dots
        // Find which tile is active
        int active_idx = 0;
        for (int i = 0; i < APP_COUNT; i++) {
            if (tiles[i] == active) {
                active_idx = i;
                break;
            }
        }
        // Dot update logic would go here
    }
}

// Note: ui_create_header is defined in ui_common.h

// =============================================================================
// Main UI Initialization
// =============================================================================

void ui_main_init(void) {
    // Initialize styles
    ui_styles_init();

    // Get the active screen
    lv_obj_t* scr = lv_scr_act();
    lv_obj_clean(scr);
    lv_obj_set_style_bg_color(scr, COLOR_BG_DARK, 0);

    // Create status bar
    ui_status_bar_create(scr);

    // Create tileview for swipe navigation (Clock <-> Menu)
    tileview = lv_tileview_create(scr);
    lv_obj_set_size(tileview, LCD_WIDTH, LCD_HEIGHT - 24);
    lv_obj_align(tileview, LV_ALIGN_TOP_MID, 0, 24);
    lv_obj_set_style_bg_color(tileview, COLOR_BG_DARK, 0);

    // Tile 0: Clock (Home)
    // Tile 1: App Menu
    tiles[0] = lv_tileview_add_tile(tileview, 0, 0, LV_DIR_RIGHT);
    tiles[1] = lv_tileview_add_tile(tileview, 1, 0, LV_DIR_LEFT);

    lv_obj_set_style_bg_color(tiles[0], COLOR_BG_DARK, 0);
    lv_obj_set_style_bg_color(tiles[1], COLOR_BG_DARK, 0);

    // Create screens
    ui_clock_create(tiles[0]);   // Clock on home
    ui_menu_create(tiles[1]);    // App menu
    
    // Make sure we start at tile 0 (clock)
    lv_obj_set_tile(tileview, tiles[0], LV_ANIM_OFF);
}

// =============================================================================

#endif // UI_MAIN_H
