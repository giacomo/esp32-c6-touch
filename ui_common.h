#ifndef UI_COMMON_H
#define UI_COMMON_H

#include <lvgl.h>
#include "config.h"
#include "ui_styles.h"

// =============================================================================
// Common UI Components
// =============================================================================

// Creates a standard app header with back button and title
// Returns the content area below the header
static lv_obj_t* ui_create_app_header(lv_obj_t* parent, const char* title, 
                                       lv_event_cb_t back_cb) {
    // Header container - 40px height for back button + title
    lv_obj_t* header = lv_obj_create(parent);
    lv_obj_set_size(header, LCD_WIDTH, 40);
    lv_obj_set_pos(header, 0, 0);
    lv_obj_set_style_bg_opa(header, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(header, 0, 0);
    lv_obj_set_style_pad_all(header, 4, 0);
    lv_obj_clear_flag(header, LV_OBJ_FLAG_SCROLLABLE);

    // Back button - top-left
    lv_obj_t* back_btn = lv_btn_create(header);
    lv_obj_set_size(back_btn, 32, 32);
    lv_obj_set_pos(back_btn, 0, 0);
    lv_obj_set_style_bg_color(back_btn, COLOR_BG_CARD, 0);
    lv_obj_set_style_radius(back_btn, 6, 0);
    lv_obj_add_event_cb(back_btn, back_cb, LV_EVENT_CLICKED, NULL);
    
    lv_obj_t* back_label = lv_label_create(back_btn);
    lv_label_set_text(back_label, LV_SYMBOL_LEFT);
    lv_obj_center(back_label);
    lv_obj_set_style_text_color(back_label, COLOR_TEXT_PRIMARY, 0);

    // Title - centered
    lv_obj_t* title_label = lv_label_create(header);
    lv_label_set_text(title_label, title);
    lv_obj_align(title_label, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_text_color(title_label, COLOR_TEXT_PRIMARY, 0);
    lv_obj_set_style_text_font(title_label, &lv_font_montserrat_18, 0);

    // Content area below header
    lv_obj_t* content = lv_obj_create(parent);
    lv_obj_set_size(content, LCD_WIDTH, LCD_HEIGHT - 24 - 40);  // Screen - statusbar - header
    lv_obj_set_pos(content, 0, 40);
    lv_obj_set_style_bg_opa(content, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(content, 0, 0);
    lv_obj_set_style_pad_all(content, 0, 0);
    lv_obj_set_style_radius(content, 0, 0);

    return content;
}

#endif // UI_COMMON_H
