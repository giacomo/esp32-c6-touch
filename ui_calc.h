#ifndef UI_CALC_H
#define UI_CALC_H

#include <lvgl.h>
#include "config.h"
#include "ui_styles.h"
#include "lang.h"

// =============================================================================
// Calculator State
// =============================================================================

static lv_obj_t* calc_display = NULL;
static lv_obj_t* calc_back_btn = NULL;
static char calc_buffer[32] = "0";
static char calc_display_buffer[64] = "0";  // Neuer Buffer für Display
static double calc_operand1 = 0;
static double calc_operand2 = 0;
static char calc_operator = 0;
static bool calc_new_input = true;

// =============================================================================
// Calculator Logic
// =============================================================================

// Forward declaration
static void calc_calculate(void);

static void calc_update_display(void) {
    if (calc_display) {
        lv_label_set_text(calc_display, calc_display_buffer);
    }
}

static void calc_clear(void) {
    strcpy(calc_buffer, "0");
    strcpy(calc_display_buffer, "0");
    calc_operand1 = 0;
    calc_operand2 = 0;
    calc_operator = 0;
    calc_new_input = true;
    calc_update_display();
}

static void calc_input_digit(char digit) {
    if (calc_new_input) {
        calc_buffer[0] = digit;
        calc_buffer[1] = '\0';
        calc_new_input = false;
    } else {
        if (strlen(calc_buffer) < 12) {
            int len = strlen(calc_buffer);
            calc_buffer[len] = digit;
            calc_buffer[len + 1] = '\0';
        }
    }
    
    // Update display mit Operator
    if (calc_operator != 0) {
        snprintf(calc_display_buffer, sizeof(calc_display_buffer), "%.10g %c %s", 
                 calc_operand1, calc_operator, calc_buffer);
    } else {
        strcpy(calc_display_buffer, calc_buffer);
    }
    calc_update_display();
}

static void calc_input_decimal(void) {
    if (calc_new_input) {
        strcpy(calc_buffer, "0.");
        calc_new_input = false;
    } else if (!strchr(calc_buffer, '.')) {
        strcat(calc_buffer, ".");
    }
    
    // Update display
    if (calc_operator != 0) {
        snprintf(calc_display_buffer, sizeof(calc_display_buffer), "%.10g %c %s", 
                 calc_operand1, calc_operator, calc_buffer);
    } else {
        strcpy(calc_display_buffer, calc_buffer);
    }
    calc_update_display();
}

static void calc_input_operator(char op) {
    // Wenn bereits ein Operator aktiv ist, berechne erst das Ergebnis
    if (calc_operator != 0 && !calc_new_input) {
        calc_calculate();
    }
    
    calc_operand1 = atof(calc_buffer);
    calc_operator = op;
    calc_new_input = true;
    
    // Zeige Rechnung im Display
    snprintf(calc_display_buffer, sizeof(calc_display_buffer), "%.10g %c", calc_operand1, op);
    calc_update_display();
}

static void calc_calculate(void) {
    if (calc_operator == 0) return;

    calc_operand2 = atof(calc_buffer);
    double result = 0;

    switch (calc_operator) {
        case '+': result = calc_operand1 + calc_operand2; break;
        case '-': result = calc_operand1 - calc_operand2; break;
        case '*': result = calc_operand1 * calc_operand2; break;
        case '/':
            if (calc_operand2 != 0) {
                result = calc_operand1 / calc_operand2;
            } else {
                strcpy(calc_display_buffer, "Error");
                calc_update_display();
                calc_new_input = true;
                calc_operator = 0;
                return;
            }
            break;
    }

    // Format result
    if (fabs(result) < 0.0001 && result != 0) {
        snprintf(calc_buffer, sizeof(calc_buffer), "%.2e", result);
    } else if (result == (long)result && fabs(result) < 1e9) {
        snprintf(calc_buffer, sizeof(calc_buffer), "%ld", (long)result);
    } else {
        snprintf(calc_buffer, sizeof(calc_buffer), "%.6g", result);
    }
    
    strcpy(calc_display_buffer, calc_buffer);
    calc_update_display();
    calc_operand1 = result;
    calc_operator = 0;
    calc_new_input = true;
}

static void calc_negate(void) {
    if (calc_buffer[0] == '-') {
        memmove(calc_buffer, calc_buffer + 1, strlen(calc_buffer));
    } else if (strcmp(calc_buffer, "0") != 0) {
        memmove(calc_buffer + 1, calc_buffer, strlen(calc_buffer) + 1);
        calc_buffer[0] = '-';
    }
    
    // Update display
    if (calc_operator != 0) {
        snprintf(calc_display_buffer, sizeof(calc_display_buffer), "%.10g %c %s", 
                 calc_operand1, calc_operator, calc_buffer);
    } else {
        strcpy(calc_display_buffer, calc_buffer);
    }
    calc_update_display();
}

// =============================================================================
// Event Callbacks
// =============================================================================

// Calculator button map - improved 4x4 layout
static const char* calc_map[] = {
    "7", "8", "9", "/", "\n",
    "4", "5", "6", "*", "\n",
    "1", "2", "3", "-", "\n",
    "C", "0", ".", "+", "\n",
    " ", "=", " ", " ", ""
};

// Event handler for calculator
static void calc_event_handler(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
    
    lv_obj_t* obj = lv_event_get_target(e);
    uint32_t id = lv_btnmatrix_get_selected_btn(obj);
    const char* txt = lv_btnmatrix_get_btn_text(obj, id);
    
    if (!txt || txt[0] == ' ') return;  // Skip empty buttons
    
    // Handle button presses
    if (strcmp(txt, "C") == 0) {
        calc_clear();
    } else if (strcmp(txt, "=") == 0) {
        calc_calculate();
    } else if (strcmp(txt, "+") == 0 || strcmp(txt, "-") == 0 || 
               strcmp(txt, "*") == 0 || strcmp(txt, "/") == 0) {
        calc_input_operator(txt[0]);
    } else if (strcmp(txt, ".") == 0) {
        calc_input_decimal();
    } else if (txt[0] >= '0' && txt[0] <= '9') {
        calc_input_digit(txt[0]);
    }
}

static void calc_back_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        extern void ui_main_back_to_home(void);
        ui_main_back_to_home();
    }
}

void ui_calc_create(lv_obj_t* parent) {
    // Create standard header with back button
    lv_obj_t* content = ui_create_app_header(parent, _(STR_CALC_TITLE), calc_back_cb);
    
    // Disable scrolling for calculator
    lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLLABLE);

    // Display - using label instead of textarea for better control
    calc_display = lv_label_create(content);
    lv_obj_set_size(calc_display, 210, 50);
    lv_obj_set_pos(calc_display, 15, 5);
    lv_label_set_text(calc_display, "0");
    lv_obj_set_style_text_align(calc_display, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_style_text_font(calc_display, &lv_font_montserrat_24, 0);
    lv_obj_set_style_bg_color(calc_display, COLOR_BG_INPUT, 0);
    lv_obj_set_style_bg_opa(calc_display, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(calc_display, 10, 0);
    lv_obj_set_style_radius(calc_display, 6, 0);
    lv_label_set_long_mode(calc_display, LV_LABEL_LONG_CLIP);  // Changed from SCROLL_CIRCULAR to CLIP

    // Initialize calculator state
    calc_clear();

    // Button matrix below display - now 5 rows for = button
    lv_obj_t* btnm = lv_btnmatrix_create(content);
    lv_obj_set_size(btnm, 210, 180);
    lv_obj_set_pos(btnm, 15, 60);
    lv_btnmatrix_set_map(btnm, calc_map);
    lv_obj_add_event_cb(btnm, calc_event_handler, LV_EVENT_VALUE_CHANGED, NULL);
    
    // Hide empty buttons (spaces)
    lv_btnmatrix_set_btn_ctrl(btnm, 16, LV_BTNMATRIX_CTRL_HIDDEN);  // First space
    lv_btnmatrix_set_btn_ctrl(btnm, 18, LV_BTNMATRIX_CTRL_HIDDEN);  // Third space
    lv_btnmatrix_set_btn_ctrl(btnm, 19, LV_BTNMATRIX_CTRL_HIDDEN);  // Fourth space
    
    // Make = button span 2 columns
    lv_btnmatrix_set_btn_width(btnm, 17, 2);  // = button (index 17)
    
    // Style = button differently
    static lv_style_t style_btn_equal;
    lv_style_init(&style_btn_equal);
    lv_style_set_bg_color(&style_btn_equal, COLOR_SUCCESS);
    lv_obj_add_style(btnm, &style_btn_equal, LV_PART_ITEMS | LV_STATE_CHECKED);

    Serial.println("[Calc] UI created");
}

#endif // UI_CALC_H
