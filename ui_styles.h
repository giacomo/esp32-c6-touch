#ifndef UI_STYLES_H
#define UI_STYLES_H

#include <lvgl.h>

// =============================================================================
// Color Palette - Modern Dark Theme
// =============================================================================

// Background colors
#define COLOR_BG_DARK       lv_color_hex(0x1A1A2E)  // Main background
#define COLOR_BG_CARD       lv_color_hex(0x16213E)  // Card background
#define COLOR_BG_INPUT      lv_color_hex(0x0F3460)  // Input fields

// Accent colors
#define COLOR_PRIMARY       lv_color_hex(0xE94560)  // Primary accent (red-pink)
#define COLOR_SECONDARY     lv_color_hex(0x00D9FF)  // Secondary accent (cyan)
#define COLOR_SUCCESS       lv_color_hex(0x00E676)  // Success green
#define COLOR_WARNING       lv_color_hex(0xFFAB00)  // Warning orange
#define COLOR_ERROR         lv_color_hex(0xFF5252)  // Error red

// Text colors
#define COLOR_TEXT_PRIMARY  lv_color_hex(0xFFFFFF)  // White text
#define COLOR_TEXT_SECONDARY lv_color_hex(0xB0B0B0) // Gray text
#define COLOR_TEXT_DISABLED lv_color_hex(0x606060)  // Disabled text

// App icon colors
#define COLOR_RADIO_ICON    lv_color_hex(0xFF6B6B)  // Radio - coral
#define COLOR_AIBOT_ICON    lv_color_hex(0x4ECDC4)  // AI Bot - teal
#define COLOR_CALC_ICON     lv_color_hex(0xFFE66D)  // Calculator - yellow
#define COLOR_INFO_ICON     lv_color_hex(0x95E1D3)  // Info - mint

// =============================================================================
// Style Variables
// =============================================================================

static lv_style_t style_bg;
static lv_style_t style_card;
static lv_style_t style_btn;
static lv_style_t style_btn_pressed;
static lv_style_t style_title;
static lv_style_t style_text;
static lv_style_t style_text_small;
static lv_style_t style_icon_btn;
static lv_style_t style_status_bar;
static lv_style_t style_list_item;

// =============================================================================
// Style Initialization
// =============================================================================

static void ui_styles_init(void) {
    // Background style
    lv_style_init(&style_bg);
    lv_style_set_bg_color(&style_bg, COLOR_BG_DARK);
    lv_style_set_bg_opa(&style_bg, LV_OPA_COVER);
    lv_style_set_border_width(&style_bg, 0);
    lv_style_set_pad_all(&style_bg, 0);

    // Card style
    lv_style_init(&style_card);
    lv_style_set_bg_color(&style_card, COLOR_BG_CARD);
    lv_style_set_bg_opa(&style_card, LV_OPA_COVER);
    lv_style_set_radius(&style_card, 12);
    lv_style_set_pad_all(&style_card, 10);
    lv_style_set_border_width(&style_card, 0);
    lv_style_set_shadow_width(&style_card, 10);
    lv_style_set_shadow_opa(&style_card, LV_OPA_20);
    lv_style_set_shadow_color(&style_card, lv_color_black());

    // Button style
    lv_style_init(&style_btn);
    lv_style_set_bg_color(&style_btn, COLOR_PRIMARY);
    lv_style_set_bg_opa(&style_btn, LV_OPA_COVER);
    lv_style_set_radius(&style_btn, 8);
    lv_style_set_text_color(&style_btn, COLOR_TEXT_PRIMARY);
    lv_style_set_pad_ver(&style_btn, 10);
    lv_style_set_pad_hor(&style_btn, 20);
    lv_style_set_border_width(&style_btn, 0);

    // Button pressed style
    lv_style_init(&style_btn_pressed);
    lv_style_set_bg_color(&style_btn_pressed, lv_color_darken(COLOR_PRIMARY, LV_OPA_20));
    lv_style_set_transform_width(&style_btn_pressed, -2);
    lv_style_set_transform_height(&style_btn_pressed, -2);

    // Title text style
    lv_style_init(&style_title);
    lv_style_set_text_color(&style_title, COLOR_TEXT_PRIMARY);
    lv_style_set_text_font(&style_title, &lv_font_montserrat_20);

    // Normal text style
    lv_style_init(&style_text);
    lv_style_set_text_color(&style_text, COLOR_TEXT_PRIMARY);
    lv_style_set_text_font(&style_text, &lv_font_montserrat_14);

    // Small text style
    lv_style_init(&style_text_small);
    lv_style_set_text_color(&style_text_small, COLOR_TEXT_SECONDARY);
    lv_style_set_text_font(&style_text_small, &lv_font_montserrat_12);

    // Icon button style (for app icons)
    lv_style_init(&style_icon_btn);
    lv_style_set_radius(&style_icon_btn, 16);
    lv_style_set_bg_opa(&style_icon_btn, LV_OPA_COVER);
    lv_style_set_text_color(&style_icon_btn, COLOR_TEXT_PRIMARY);
    lv_style_set_text_font(&style_icon_btn, &lv_font_montserrat_24);
    lv_style_set_pad_all(&style_icon_btn, 15);
    lv_style_set_border_width(&style_icon_btn, 0);
    lv_style_set_shadow_width(&style_icon_btn, 15);
    lv_style_set_shadow_opa(&style_icon_btn, LV_OPA_30);

    // Status bar style
    lv_style_init(&style_status_bar);
    lv_style_set_bg_color(&style_status_bar, lv_color_darken(COLOR_BG_DARK, LV_OPA_10));
    lv_style_set_bg_opa(&style_status_bar, LV_OPA_COVER);
    lv_style_set_pad_ver(&style_status_bar, 4);
    lv_style_set_pad_hor(&style_status_bar, 8);
    lv_style_set_border_width(&style_status_bar, 0);

    // List item style
    lv_style_init(&style_list_item);
    lv_style_set_bg_color(&style_list_item, COLOR_BG_CARD);
    lv_style_set_bg_opa(&style_list_item, LV_OPA_COVER);
    lv_style_set_radius(&style_list_item, 8);
    lv_style_set_pad_all(&style_list_item, 10);
    lv_style_set_border_width(&style_list_item, 0);
}

// =============================================================================
// UI Symbols (Using built-in LVGL symbols + custom text)
// =============================================================================

#define ICON_RADIO      LV_SYMBOL_AUDIO
#define ICON_AIBOT      LV_SYMBOL_EYE_OPEN
#define ICON_CALC       LV_SYMBOL_KEYBOARD
#define ICON_INFO       LV_SYMBOL_SETTINGS
#define ICON_WIFI       LV_SYMBOL_WIFI
#define ICON_BATTERY    LV_SYMBOL_BATTERY_FULL
#define ICON_PLAY       LV_SYMBOL_PLAY
#define ICON_PAUSE      LV_SYMBOL_PAUSE
#define ICON_STOP       LV_SYMBOL_STOP
#define ICON_NEXT       LV_SYMBOL_NEXT
#define ICON_PREV       LV_SYMBOL_PREV
#define ICON_VOLUME     LV_SYMBOL_VOLUME_MAX
#define ICON_MIC        LV_SYMBOL_AUDIO
#define ICON_SEND       LV_SYMBOL_OK
#define ICON_BACK       LV_SYMBOL_LEFT
#define ICON_HOME       LV_SYMBOL_HOME

#endif // UI_STYLES_H
