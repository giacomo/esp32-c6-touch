#ifndef UI_AIBOT_H
#define UI_AIBOT_H

#include <lvgl.h>
#include "config.h"
#include "ui_styles.h"
#include "lang.h"

// =============================================================================
// AI Bot UI Objects
// =============================================================================

static lv_obj_t* aibot_chat_list = NULL;
static lv_obj_t* aibot_mic_btn = NULL;
static lv_obj_t* aibot_status_label = NULL;
static lv_obj_t* aibot_service_dropdown = NULL;
static lv_obj_t* aibot_back_btn = NULL;

// Recording state
static bool is_recording = false;

// Callbacks
typedef void (*aibot_record_start_cb_t)(void);
typedef void (*aibot_record_stop_cb_t)(void);
typedef void (*aibot_service_change_cb_t)(AIServiceType service);
typedef void (*aibot_cleanup_cb_t)(void);  // Add cleanup callback

static aibot_record_start_cb_t on_record_start = NULL;
static aibot_record_stop_cb_t on_record_stop = NULL;
static aibot_service_change_cb_t on_service_change = NULL;
static aibot_cleanup_cb_t on_cleanup = NULL;

// =============================================================================
// Event Callbacks
// =============================================================================

static void aibot_back_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        // Cleanup audio files before leaving
        if (on_cleanup) on_cleanup();
        
        // Navigate back to home
        extern void ui_main_back_to_home(void);
        ui_main_back_to_home();
    }
}

// Timer callback for delayed recording stop processing
static void aibot_process_recording_cb(lv_timer_t* timer) {
    // This runs AFTER UI has updated - now we can do the slow processing
    if (on_record_stop) {
        on_record_stop();
    }
    // NOTE: Button re-enabling is done in SmartRadio.ino after ALL processing
    // Don't re-enable here - it happens too early!
    
    // Delete one-shot timer
    lv_timer_del(timer);
}

// Function to re-enable button (called from main code after all processing)
void ui_aibot_enable_mic_button() {
    if (aibot_mic_btn) {
        lv_obj_clear_state(aibot_mic_btn, LV_STATE_DISABLED);
    }
}

static void aibot_mic_pressed_cb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);

    if (code == LV_EVENT_CLICKED) {
        // Debounce: ignore clicks within 300ms
        static unsigned long lastClick = 0;
        if (millis() - lastClick < 300) {
            return;
        }
        lastClick = millis();
        
        // Toggle recording state
        bool new_state = !is_recording;
        
        if (new_state) {
            // User wants to START recording
            if (aibot_status_label) {
                lv_label_set_text(aibot_status_label, _(STR_AIBOT_LISTENING));
            }
            lv_obj_set_style_bg_color(aibot_mic_btn, COLOR_ERROR, 0);
            lv_obj_set_style_shadow_color(aibot_mic_btn, COLOR_ERROR, 0);
            lv_obj_t* mic_icon = lv_obj_get_child(aibot_mic_btn, 0);
            if (mic_icon) {
                lv_label_set_text(mic_icon, LV_SYMBOL_STOP);
            }
            
            // Try to start - if it fails, callback will reset UI
            if (on_record_start) {
                on_record_start();
                // Only set is_recording to true if callback succeeded
                // (callback will call ui_aibot_set_status on failure which resets is_recording)
                is_recording = true;
            }
        }
        else {
            // User wants to STOP recording
            is_recording = false;
            
            // 1. UPDATE UI IMMEDIATELY
            if (aibot_status_label) {
                lv_label_set_text(aibot_status_label, _(STR_AIBOT_THINKING));
            }
            lv_obj_set_style_bg_color(aibot_mic_btn, COLOR_PRIMARY, 0);
            lv_obj_set_style_shadow_color(aibot_mic_btn, COLOR_PRIMARY, 0);
            lv_obj_t* mic_icon = lv_obj_get_child(aibot_mic_btn, 0);
            if (mic_icon) {
                lv_label_set_text(mic_icon, ICON_MIC);
            }
            
            // 2. DISABLE BUTTON during processing
            lv_obj_add_state(aibot_mic_btn, LV_STATE_DISABLED);
            
            // 3. Force UI refresh NOW (exit event handler quickly)
            lv_obj_invalidate(aibot_mic_btn);
            
            // 4. Schedule processing via timer (after UI updates)
            // This allows the UI to render before the blocking processing starts
            lv_timer_create(aibot_process_recording_cb, 100, NULL);
        }
    }
}

static void aibot_service_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED) {
        lv_obj_t* dd = lv_event_get_target(e);
        int idx = lv_dropdown_get_selected(dd);
        AIServiceType service = (idx == 0) ? AI_OPENAI : AI_CLAUDE;
        if (on_service_change) on_service_change(service);
    }
}

// =============================================================================
// AI Bot UI Creation
// =============================================================================

void ui_aibot_create(lv_obj_t* parent) {
    // Create standard header with back button
    lv_obj_t* content = ui_create_app_header(parent, _(STR_AIBOT_TITLE), aibot_back_cb);
    
    // Reset recording state
    is_recording = false;

    // Service selector
    lv_obj_t* service_cont = lv_obj_create(content);
    lv_obj_set_size(service_cont, 210, 30);
    lv_obj_set_pos(service_cont, 15, 5);
    lv_obj_set_style_bg_opa(service_cont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(service_cont, 0, 0);
    lv_obj_clear_flag(service_cont, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* svc_lbl = lv_label_create(service_cont);
    lv_label_set_text(svc_lbl, "AI:");
    lv_obj_align(svc_lbl, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_text_color(svc_lbl, COLOR_TEXT_SECONDARY, 0);

    aibot_service_dropdown = lv_dropdown_create(service_cont);
    lv_dropdown_set_options(aibot_service_dropdown, "OpenAI\nClaude");
    lv_obj_set_size(aibot_service_dropdown, 150, 30);
    lv_obj_align(aibot_service_dropdown, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_bg_color(aibot_service_dropdown, COLOR_BG_INPUT, 0);
    lv_obj_set_style_border_width(aibot_service_dropdown, 0, 0);
    lv_obj_set_style_text_font(aibot_service_dropdown, &lv_font_montserrat_12, 0);
    lv_obj_add_event_cb(aibot_service_dropdown, aibot_service_cb, LV_EVENT_VALUE_CHANGED, NULL);

    // Chat display area
    aibot_chat_list = lv_obj_create(content);
    lv_obj_set_size(aibot_chat_list, 210, 90);
    lv_obj_set_pos(aibot_chat_list, 15, 40);
    lv_obj_set_scrollbar_mode(aibot_chat_list, LV_SCROLLBAR_MODE_AUTO);  // Enable scrollbar
    lv_obj_add_style(aibot_chat_list, &style_card, 0);
    lv_obj_set_flex_flow(aibot_chat_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(aibot_chat_list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(aibot_chat_list, 8, 0);
    lv_obj_set_scroll_dir(aibot_chat_list, LV_DIR_VER);
    lv_obj_add_flag(aibot_chat_list, LV_OBJ_FLAG_SCROLLABLE);  // Ensure scrollable

    // Status label
    aibot_status_label = lv_label_create(content);
    lv_label_set_text(aibot_status_label, _(STR_AIBOT_TAP_TO_SPEAK));
    lv_obj_align(aibot_status_label, LV_ALIGN_BOTTOM_MID, 0, -55);
    lv_obj_set_style_text_color(aibot_status_label, COLOR_TEXT_SECONDARY, 0);
    lv_obj_set_style_text_font(aibot_status_label, &lv_font_montserrat_12, 0);

    // Large microphone button
    aibot_mic_btn = lv_btn_create(content);
    lv_obj_set_size(aibot_mic_btn, 50, 50);
    lv_obj_align(aibot_mic_btn, LV_ALIGN_BOTTOM_MID, 0, -5);
    lv_obj_set_style_bg_color(aibot_mic_btn, COLOR_PRIMARY, 0);
    lv_obj_set_style_radius(aibot_mic_btn, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_shadow_width(aibot_mic_btn, 20, 0);
    lv_obj_set_style_shadow_color(aibot_mic_btn, COLOR_PRIMARY, 0);
    lv_obj_set_style_shadow_opa(aibot_mic_btn, LV_OPA_50, 0);
    lv_obj_add_event_cb(aibot_mic_btn, aibot_mic_pressed_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t* mic_icon = lv_label_create(aibot_mic_btn);
    lv_label_set_text(mic_icon, ICON_MIC);
    lv_obj_center(mic_icon);
    lv_obj_set_style_text_font(mic_icon, &lv_font_montserrat_28, 0);
}

// =============================================================================
// AI Bot UI Update Functions
// =============================================================================

static void ui_aibot_add_message(const char* text, bool is_user) {
    if (!aibot_chat_list) return;

    lv_obj_t* bubble = lv_obj_create(aibot_chat_list);
    lv_obj_set_size(bubble, 190, LV_SIZE_CONTENT);  // Fixed width for consistent alignment
    lv_obj_set_style_bg_color(bubble, is_user ? COLOR_PRIMARY : COLOR_BG_INPUT, 0);
    lv_obj_set_style_radius(bubble, 12, 0);
    lv_obj_set_style_pad_all(bubble, 8, 0);
    lv_obj_set_style_border_width(bubble, 0, 0);
    lv_obj_clear_flag(bubble, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* label = lv_label_create(bubble);
    lv_label_set_text(label, text);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);  // Wrap text instead of clipping
    lv_obj_set_width(label, 174);  // Full bubble width minus padding
    lv_obj_set_style_text_color(label, COLOR_TEXT_PRIMARY, 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);

    // Scroll to bottom
    lv_obj_scroll_to_y(aibot_chat_list, LV_COORD_MAX, LV_ANIM_ON);
}

// Add system message (centered, grey) for status/errors
lv_obj_t* ui_aibot_add_system_message(const char* text) {
    if (!aibot_chat_list) return NULL;

    lv_obj_t* bubble = lv_obj_create(aibot_chat_list);
    lv_obj_set_size(bubble, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_max_width(bubble, 200, 0);  // Wider: 160 -> 200
    lv_obj_set_style_bg_color(bubble, COLOR_BG_CARD, 0);
    lv_obj_set_style_radius(bubble, 8, 0);
    lv_obj_set_style_pad_all(bubble, 8, 0);  // More padding: 6 -> 8
    lv_obj_set_style_border_width(bubble, 0, 0);
    lv_obj_clear_flag(bubble, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_align(bubble, LV_ALIGN_CENTER, 0);

    lv_obj_t* label = lv_label_create(bubble);
    lv_label_set_text(label, text);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);  // Enable word wrap
    lv_obj_set_width(label, 184);  // Set fixed width for wrapping (200 - 16 padding)
    lv_obj_set_style_text_color(label, COLOR_TEXT_DISABLED, 0);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);

    // Scroll to bottom
    lv_obj_scroll_to_y(aibot_chat_list, LV_COORD_MAX, LV_ANIM_ON);
    
    return bubble;  // Return so it can be deleted later
}

void ui_aibot_add_user_message(const char* text) {
    ui_aibot_add_message(text, true);
}

void ui_aibot_add_ai_message(const char* text) {
    ui_aibot_add_message(text, false);
}

void ui_aibot_set_status(const char* status) {
    if (aibot_status_label) {
        lv_label_set_text(aibot_status_label, status);
        // No lv_refr_now() - LVGL updates automatically, and it slows down network!
    }
    // Don't reset button state here - let the button handle its own state
}

void ui_aibot_clear_chat(void) {
    if (aibot_chat_list) {
        lv_obj_clean(aibot_chat_list);
    }
}

void ui_aibot_set_callbacks(aibot_record_start_cb_t start, aibot_record_stop_cb_t stop,
                             aibot_service_change_cb_t service) {
    on_record_start = start;
    on_record_stop = stop;
    on_service_change = service;
}

void ui_aibot_set_cleanup_callback(aibot_cleanup_cb_t cleanup) {
    on_cleanup = cleanup;
}

// Remove ui_aibot_load_history() - will be called from SmartRadio.ino instead

#endif // UI_AIBOT_H
