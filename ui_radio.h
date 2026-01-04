#ifndef UI_RADIO_H
#define UI_RADIO_H

#include <lvgl.h>
#include "config.h"
#include "ui_styles.h"
#include "lang.h"

// =============================================================================
// Radio UI Objects - Simple station list only
// =============================================================================

static lv_obj_t* radio_list = NULL;
static lv_obj_t* radio_title = NULL;
static lv_obj_t* radio_back_btn = NULL;  // Add back button

static int current_station = -1;

// Callback function types
typedef void (*radio_play_cb_t)(int station_index);
typedef void (*radio_stop_cb_t)(void);
typedef void (*radio_volume_cb_t)(int volume);

static radio_play_cb_t on_radio_play = NULL;
static radio_stop_cb_t on_radio_stop = NULL;
static radio_volume_cb_t on_radio_volume = NULL;

// =============================================================================
// Event Callbacks
// =============================================================================

static void radio_back_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        // Stop playback if active
        if (on_radio_stop) {
            on_radio_stop();
        }
        // Hide the Now Playing screen if it's visible
        extern void ui_nowplaying_hide(void);
        ui_nowplaying_hide();
        // Navigate back to home
        extern void ui_main_back_to_home(void);
        ui_main_back_to_home();
    }
}

static void radio_station_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        int idx = (int)(intptr_t)lv_event_get_user_data(e);
        current_station = idx;

        // Play the selected station (Now Playing screen will show)
        if (on_radio_play) {
            on_radio_play(current_station);
        }
    }
}

// =============================================================================
// Radio UI Creation - Simple station list
// =============================================================================

void ui_radio_create(lv_obj_t* parent) {
    // Create standard header with back button
    lv_obj_t* content = ui_create_app_header(parent, "Select Station", radio_back_cb);

    // Stations List - full width
    radio_list = lv_obj_create(content);
    lv_obj_set_size(radio_list, LCD_WIDTH - 8, LCD_HEIGHT - 24 - 40 - 8);
    lv_obj_set_pos(radio_list, 4, 4);
    lv_obj_set_style_bg_color(radio_list, COLOR_BG_DARK, 0);
    lv_obj_set_style_radius(radio_list, 0, 0);
    lv_obj_set_style_border_width(radio_list, 0, 0);
    lv_obj_set_style_pad_all(radio_list, 4, 0);
    lv_obj_set_style_pad_row(radio_list, 4, 0);
    lv_obj_set_flex_flow(radio_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(radio_list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(radio_list, LV_SCROLLBAR_MODE_AUTO);

    Serial.println("[Radio] UI created");
}

// =============================================================================
// Add station to list
// =============================================================================

void ui_radio_add_station(int index, const char* name) {
    if (!radio_list) return;

    lv_obj_t* btn = lv_btn_create(radio_list);
    lv_obj_set_size(btn, LCD_WIDTH - 24, 36);
    lv_obj_set_style_bg_color(btn, COLOR_BG_CARD, 0);
    lv_obj_set_style_bg_color(btn, COLOR_PRIMARY, LV_STATE_PRESSED);
    lv_obj_set_style_radius(btn, 6, 0);
    lv_obj_add_event_cb(btn, radio_station_cb, LV_EVENT_CLICKED, (void*)(intptr_t)index);

    lv_obj_t* label = lv_label_create(btn);
    lv_label_set_text(label, name);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 8, 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_14, 0);
}

void ui_radio_clear_stations(void) {
    if (radio_list) {
        lv_obj_clean(radio_list);
    }
    current_station = -1;
}

void ui_radio_set_callbacks(radio_play_cb_t play, radio_stop_cb_t stop, radio_volume_cb_t volume) {
    on_radio_play = play;
    on_radio_stop = stop;
    on_radio_volume = volume;
}

// Keep these for compatibility (no-op now)
void ui_radio_update_play_time(const char* time_str) { }
void ui_radio_reset_play_time(void) { }

#endif // UI_RADIO_H
