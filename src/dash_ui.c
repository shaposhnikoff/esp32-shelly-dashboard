/* The 1024 x 600 screen from design/. Text is placed by its baseline, as
 * measured in the design, so fonts can change without moving lines. */
#include "dash_ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "fonts/dash_fonts.h"
#include "lvgl.h"

typedef struct {
    unsigned background, text, muted, line, scale_off, accent;
} theme_t;

/* Same values as design/themes.json. */
static const theme_t themes[] = {
    {0x0B0B0C, 0xECE8E0, 0x8A8883, 0x33322F, 0x3A3936, 0xFF6A2E},
    {0x080101, 0xF0483A, 0xC03A2F, 0x3A100C, 0x451410, 0xFF8A78},
};

enum { ROW_X = 528, ROW_STEP = 174, VALUE_RIGHT = 922, UNIT_RIGHT = 958, ALERT_PAD = 10 };

static dash_limits_t limits;
static int voltage_states[SHELLY_PHASES];
static lv_obj_t *screen, *header, *total, *total_unit, *scale_labels[2], *ticks[DASH_TICKS];
static struct {
    lv_obj_t *line, *name, *power, *power_unit, *alert, *voltage, *voltage_unit, *current,
        *current_unit;
} rows[SHELLY_PHASES];

static lv_obj_t *rect(int x, int y, int width, int height)
{
    lv_obj_t *object = lv_obj_create(screen);
    lv_obj_remove_style_all(object);
    lv_obj_set_pos(object, x, y);
    lv_obj_set_size(object, width, height);
    lv_obj_set_style_bg_opa(object, LV_OPA_COVER, 0);
    return object;
}

static lv_obj_t *text(int x, int baseline, const lv_font_t *font, const char *value)
{
    lv_obj_t *label = lv_label_create(screen);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_pos(label, x, baseline - (font->line_height - font->base_line));
    lv_label_set_text(label, value);
    return label;
}

static lv_obj_t *text_right(int right, int baseline, const lv_font_t *font, const char *value)
{
    enum { WIDTH = 160 };
    lv_obj_t *label = text(right - WIDTH, baseline, font, value);
    lv_obj_set_width(label, WIDTH);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_RIGHT, 0);
    return label;
}

static bool set_text(lv_obj_t *label, const char *value)
{
    if (strcmp(lv_label_get_text(label), value) == 0) {
        return false;
    }
    lv_label_set_text(label, value);
    return true;
}

/* LVGL redraws on every style write, even of the same value. */
static void set_text_color(lv_obj_t *object, unsigned color)
{
    lv_color_t value = lv_color_hex(color);
    if (lv_obj_get_style_text_color(object, 0).full != value.full) {
        lv_obj_set_style_text_color(object, value, 0);
    }
}

static void set_fill(lv_obj_t *object, unsigned color)
{
    lv_color_t value = lv_color_hex(color);
    if (lv_obj_get_style_bg_color(object, 0).full != value.full) {
        lv_obj_set_style_bg_color(object, value, 0);
    }
}

static int width_of(const char *value, const lv_font_t *font)
{
    return lv_txt_get_width(value, (uint32_t)strlen(value), font, 0, LV_TEXT_FLAG_NONE);
}

void dash_ui_init(const dash_limits_t *options)
{
    limits = *options;
    screen = lv_scr_act();
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    header = text(56, 72, &dash_header_30, "");
    lv_obj_set_style_text_letter_space(header, 3, 0);
    total = text(50, 341, &dash_total_244, "");
    lv_obj_set_style_text_letter_space(total, -2, 0);
    total_unit = text(56, 417, &dash_unit_64, "");
    for (int i = 0; i < DASH_TICKS; ++i) {
        int height = i % 5 == 0 ? 24 : 14;
        ticks[i] = rect(56 + (i * 421 + 17) / 34, 516 - height, 3, height);
    }
    char end[16];
    snprintf(end, sizeof(end), "%.0f кВт", (double)limits.max_power / 1000);
    scale_labels[0] = text(56, 547, &dash_scale_22, "0");
    scale_labels[1] = text_right(480, 547, &dash_scale_22, end);

    for (int i = 0; i < SHELLY_PHASES; ++i) {
        int y = i * ROW_STEP;
        char name[] = {'L', (char)('1' + i), 0};
        rows[i].line = rect(ROW_X, 44 + y, 440, 2);
        rows[i].name = text(ROW_X, 83 + y, &dash_name_26, name);
        lv_obj_set_style_text_letter_space(rows[i].name, 2, 0);
        rows[i].power = text(ROW_X, 195 + y, &dash_phase_128, "");
        rows[i].power_unit = text(ROW_X, 195 + y, &dash_unit_34, "");
        rows[i].alert = rect(ROW_X, 75 + y, 0, 52);
        lv_obj_add_flag(rows[i].alert, LV_OBJ_FLAG_HIDDEN);
        rows[i].voltage = text_right(VALUE_RIGHT, 117 + y, &dash_value_46, "");
        rows[i].voltage_unit = text_right(UNIT_RIGHT, 117 + y, &dash_unit_46, "В");
        rows[i].current = text_right(VALUE_RIGHT, 179 + y, &dash_value_46, "");
        rows[i].current_unit = text_right(UNIT_RIGHT, 179 + y, &dash_unit_46, "А");
    }
}

static void update_row(int i, const shelly_phase_t *phase, const theme_t *theme)
{
    char value[24];
    const char *unit = dash_power(value, sizeof(value), phase->power, 3);
    if (set_text(rows[i].power, value)) {
        lv_obj_set_x(rows[i].power_unit, ROW_X + width_of(value, &dash_phase_128) + 10);
    }
    set_text(rows[i].power_unit, unit);
    dash_current(value, sizeof(value), phase->current);
    set_text(rows[i].current, value);
    dash_voltage(value, sizeof(value), phase->voltage);
    bool changed = set_text(rows[i].voltage, value);

    bool alert = voltage_states[i] != 0;
    if (alert) {
        if (changed || lv_obj_has_flag(rows[i].alert, LV_OBJ_FLAG_HIDDEN)) {
            int left = VALUE_RIGHT - width_of(value, &dash_value_46) - ALERT_PAD;
            lv_obj_set_x(rows[i].alert, left);
            lv_obj_set_width(rows[i].alert, UNIT_RIGHT + ALERT_PAD - left);
        }
        if (lv_obj_has_flag(rows[i].alert, LV_OBJ_FLAG_HIDDEN)) {
            lv_obj_clear_flag(rows[i].alert, LV_OBJ_FLAG_HIDDEN);
        }
    } else if (!lv_obj_has_flag(rows[i].alert, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_add_flag(rows[i].alert, LV_OBJ_FLAG_HIDDEN);
    }

    unsigned voltage_color = alert ? theme->background : theme->text;
    set_fill(rows[i].line, theme->line);
    set_fill(rows[i].alert, theme->accent);
    set_text_color(rows[i].name, theme->muted);
    set_text_color(rows[i].power, theme->text);
    set_text_color(rows[i].power_unit, theme->accent);
    set_text_color(rows[i].voltage, voltage_color);
    set_text_color(rows[i].voltage_unit, voltage_color);
    set_text_color(rows[i].current, theme->text);
    set_text_color(rows[i].current_unit, theme->text);
}

void dash_ui_update(const dash_view_t *view)
{
    const theme_t *theme = &themes[view->night ? 1 : 0];
    shelly_reading_t reading = view->reading;
    if (view->link != DASH_LINK_OK) {
        reading.total_power = NAN;
        for (int i = 0; i < SHELLY_PHASES; ++i) {
            reading.phase[i] = (shelly_phase_t){NAN, NAN, NAN};
        }
    }

    for (int i = 0; i < SHELLY_PHASES; ++i) {
        voltage_states[i] = dash_voltage_state(reading.phase[i].voltage, &limits, voltage_states[i]);
    }

    char value[64];
    set_fill(screen, theme->background);
    bool warning = dash_header(value, sizeof(value), view->link, voltage_states);
    set_text(header, value);
    set_text_color(header, warning ? theme->accent : theme->text);
    const char *unit = dash_power(value, sizeof(value), reading.total_power, 4);
    set_text(total, value);
    set_text(total_unit, unit);
    set_text_color(total, theme->text);
    set_text_color(total_unit, theme->accent);

    int lit = dash_lit_ticks(reading.total_power, &limits);
    for (int i = 0; i < DASH_TICKS; ++i) {
        set_fill(ticks[i], i < lit ? theme->accent : theme->scale_off);
    }
    set_text_color(scale_labels[0], theme->muted);
    set_text_color(scale_labels[1], theme->muted);
    for (int i = 0; i < SHELLY_PHASES; ++i) {
        update_row(i, &reading.phase[i], theme);
    }
}
