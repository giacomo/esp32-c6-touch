#ifndef UI_NOWPLAYING_H
#define UI_NOWPLAYING_H

#include <lvgl.h>
#include "config.h"
#include "ui_styles.h"

// =============================================================================
// Now Playing - Compact UI for streaming
// =============================================================================

static lv_obj_t* nowplaying_screen = NULL;
static lv_obj_t* np_station_name = NULL;
static lv_obj_t* np_stop_btn = NULL;
static lv_obj_t* np_volume_slider = NULL;
static lv_obj_t* np_volume_label = NULL;

static bool np_is_playing = false;

typedef void (*np_stop_cb_t)(void);
typedef void (*np_volume_cb_t)(int vol);

static np_stop_cb_t np_on_stop = NULL;
static np_volume_cb_t np_on_volume = NULL;

void ui_nowplaying_hide(void);

// =============================================================================
// Event Handlers
// =============================================================================

static void np_stop_btn_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        if (np_on_stop) np_on_stop();
        ui_nowplaying_hide();
    }
}

static void np_volume_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
        lv_obj_t* slider = lv_event_get_target(e);
        int vol = lv_slider_get_value(slider);
        
        if (np_volume_label) {
            char buf[8];
            snprintf(buf, sizeof(buf), "%d%%", vol);
            lv_label_set_text(np_volume_label, buf);
        }
        
        if (np_on_volume) np_on_volume(vol);
    }
}

// =============================================================================
// Create Now Playing Screen
// =============================================================================

void ui_nowplaying_create(void) {
    if (nowplaying_screen) return;

    nowplaying_screen = lv_obj_create(lv_scr_act());
    lv_obj_set_size(nowplaying_screen, LCD_WIDTH, LCD_HEIGHT);
    lv_obj_set_pos(nowplaying_screen, 0, 0);
    lv_obj_set_style_bg_color(nowplaying_screen, COLOR_BG_DARK, 0);
    lv_obj_set_style_border_width(nowplaying_screen, 0, 0);
    lv_obj_set_style_radius(nowplaying_screen, 0, 0);
    lv_obj_clear_flag(nowplaying_screen, LV_OBJ_FLAG_SCROLLABLE);

    // ===== TOP: LIVE indicator =====
    lv_obj_t* live_label = lv_label_create(nowplaying_screen);
    lv_label_set_text(live_label, LV_SYMBOL_AUDIO " LIVE");
    lv_obj_align(live_label, LV_ALIGN_TOP_MID, 0, 15);
    lv_obj_set_style_text_color(live_label, COLOR_SUCCESS, 0);
    lv_obj_set_style_text_font(live_label, &lv_font_montserrat_14, 0);

    // ===== Station name =====
    np_station_name = lv_label_create(nowplaying_screen);
    lv_label_set_text(np_station_name, "Radio Station");
    lv_obj_set_width(np_station_name, LCD_WIDTH - 20);
    lv_obj_align(np_station_name, LV_ALIGN_TOP_MID, 0, 45);
    lv_obj_set_style_text_color(np_station_name, COLOR_TEXT_PRIMARY, 0);
    lv_obj_set_style_text_font(np_station_name, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_align(np_station_name, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(np_station_name, LV_LABEL_LONG_DOT);

    // ===== STOP button =====
    np_stop_btn = lv_btn_create(nowplaying_screen);
    lv_obj_set_size(np_stop_btn, 80, 80);
    lv_obj_align(np_stop_btn, LV_ALIGN_CENTER, 0, -15);
    lv_obj_set_style_bg_color(np_stop_btn, COLOR_PRIMARY, 0);
    lv_obj_set_style_radius(np_stop_btn, LV_RADIUS_CIRCLE, 0);
    lv_obj_add_event_cb(np_stop_btn, np_stop_btn_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t* stop_icon = lv_label_create(np_stop_btn);
    lv_label_set_text(stop_icon, LV_SYMBOL_STOP);
    lv_obj_center(stop_icon);
    lv_obj_set_style_text_font(stop_icon, &lv_font_montserrat_24, 0);  // Changed from 28 to 24

    // ===== VOLUME section at bottom =====
    lv_obj_t* vol_container = lv_obj_create(nowplaying_screen);
    lv_obj_set_size(vol_container, LCD_WIDTH - 20, 55);
    lv_obj_align(vol_container, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_obj_set_style_bg_color(vol_container, COLOR_BG_CARD, 0);
    lv_obj_set_style_border_width(vol_container, 0, 0);
    lv_obj_set_style_radius(vol_container, 12, 0);
    lv_obj_set_style_pad_all(vol_container, 8, 0);
    lv_obj_clear_flag(vol_container, LV_OBJ_FLAG_SCROLLABLE);

    // Volume icon
    lv_obj_t* vol_icon = lv_label_create(vol_container);
    lv_label_set_text(vol_icon, LV_SYMBOL_VOLUME_MAX);
    lv_obj_align(vol_icon, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_text_color(vol_icon, COLOR_TEXT_SECONDARY, 0);

    // Volume label
    np_volume_label = lv_label_create(vol_container);
    lv_label_set_text(np_volume_label, "50%");
    lv_obj_align(np_volume_label, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_text_color(np_volume_label, COLOR_TEXT_PRIMARY, 0);
    lv_obj_set_style_text_font(np_volume_label, &lv_font_montserrat_14, 0);

    // Volume slider
    np_volume_slider = lv_slider_create(vol_container);
    lv_obj_set_size(np_volume_slider, 110, 28);
    lv_obj_align(np_volume_slider, LV_ALIGN_CENTER, 0, 0);
    lv_slider_set_range(np_volume_slider, 0, 100);
    lv_slider_set_value(np_volume_slider, 50, LV_ANIM_OFF);
    
    lv_obj_set_style_bg_color(np_volume_slider, COLOR_BG_INPUT, LV_PART_MAIN);
    lv_obj_set_style_bg_color(np_volume_slider, COLOR_PRIMARY, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(np_volume_slider, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_pad_all(np_volume_slider, 10, LV_PART_KNOB);
    lv_obj_set_style_radius(np_volume_slider, 14, LV_PART_MAIN);
    lv_obj_set_style_radius(np_volume_slider, 14, LV_PART_INDICATOR);
    
    lv_obj_add_event_cb(np_volume_slider, np_volume_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_add_flag(nowplaying_screen, LV_OBJ_FLAG_HIDDEN);
}

// =============================================================================
// Show/Hide
// =============================================================================

void ui_nowplaying_show(const char* station_name, int volume) {
    if (!nowplaying_screen) ui_nowplaying_create();

    lv_label_set_text(np_station_name, station_name);
    lv_slider_set_value(np_volume_slider, volume, LV_ANIM_OFF);

    char buf[8];
    snprintf(buf, sizeof(buf), "%d%%", volume);
    lv_label_set_text(np_volume_label, buf);

    np_is_playing = true;
    lv_obj_clear_flag(nowplaying_screen, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(nowplaying_screen);
}

void ui_nowplaying_hide(void) {
    if (nowplaying_screen) lv_obj_add_flag(nowplaying_screen, LV_OBJ_FLAG_HIDDEN);
    np_is_playing = false;
}

bool ui_nowplaying_is_visible(void) {
    return nowplaying_screen && !lv_obj_has_flag(nowplaying_screen, LV_OBJ_FLAG_HIDDEN);
}

void ui_nowplaying_update_time(const char* time_str) { }
void ui_nowplaying_set_status(const char* status) { }

void ui_nowplaying_set_callbacks(np_stop_cb_t stop_cb, np_volume_cb_t vol_cb) {
    np_on_stop = stop_cb;
    np_on_volume = vol_cb;
}

#endif // UI_NOWPLAYING_H
