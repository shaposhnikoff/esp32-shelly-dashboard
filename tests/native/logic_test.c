#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "dash_logic.h"

static const dash_limits_t limits = {.voltage_min = 207, .voltage_max = 253, .max_power = 17250};

static void power(float watts, const char *text, const char *unit)
{
    char actual[24];
    const char *actual_unit = dash_power(actual, sizeof(actual), watts, 4);
    if (strcmp(actual, text) != 0 || strcmp(actual_unit, unit) != 0) {
        fprintf(stderr, "%f: got %s %s, want %s %s\n", (double)watts, actual, actual_unit, text, unit);
        assert(false);
    }
}

static void header(float a, float b, float c, dash_link_t link, const char *text, bool warning)
{
    char actual[64];
    const int states[] = {dash_voltage_state(a, &limits, 0), dash_voltage_state(b, &limits, 0),
                          dash_voltage_state(c, &limits, 0)};
    assert(dash_header(actual, sizeof(actual), link, states) == warning);
    assert(strcmp(actual, text) == 0);
}

int main(void)
{
    power(0, "0", "Вт");
    power(-0.4f, "0", "Вт");
    power(9999.4f, "9999", "Вт");
    power(9999.6f, "10.0", "кВт");
    power(17250, "17.2", "кВт");
    power(-999, "-999", "Вт");
    power(-1512, "-1.51", "кВт");
    power(-23456, "-23.5", "кВт");
    power(123456, "123", "кВт");
    power(NAN, "––––", "Вт");
    char text[24];
    dash_voltage(text, sizeof(text), 230);
    assert(strcmp(text, "230.0") == 0);
    dash_voltage(text, sizeof(text), NAN);
    assert(strcmp(text, "–––") == 0);
    dash_current(text, sizeof(text), 99.999f);
    assert(strcmp(text, "100.0") == 0);
    dash_current(text, sizeof(text), 6.8249f);
    assert(strcmp(text, "6.82") == 0);
    puts("PASS: numbers and units");

    header(230, 230, 230, DASH_LINK_OK, "ОБЩАЯ МОЩНОСТЬ", false);
    header(207, 253, NAN, DASH_LINK_OK, "ОБЩАЯ МОЩНОСТЬ", false);
    header(230, 230, 187.2f, DASH_LINK_OK, "НИЗКОЕ НАПРЯЖЕНИЕ L3", true);
    header(253.1f, 230, 230, DASH_LINK_OK, "ВЫСОКОЕ НАПРЯЖЕНИЕ L1", true);
    header(0, 230, 260, DASH_LINK_OK, "НАПРЯЖЕНИЕ L1, L3", true);
    header(1, 1, 1, DASH_LINK_OK, "НАПРЯЖЕНИЕ L1, L2, L3", true);
    header(230, 230, 230, DASH_LINK_NO_WIFI, "НЕТ СВЯЗИ С WI-FI", true);
    header(230, 230, 230, DASH_LINK_NO_SHELLY, "НЕТ СВЯЗИ С SHELLY", true);
    header(230, 230, 230, DASH_LINK_NO_SETTINGS, "НУЖНА НАСТРОЙКА", true);
    puts("PASS: header");

    assert(dash_voltage_state(206.9f, &limits, 0) == -1);
    assert(dash_voltage_state(207.1f, &limits, 0) == 0);
    assert(dash_voltage_state(208.9f, &limits, -1) == -1);
    assert(dash_voltage_state(209.1f, &limits, -1) == 0);
    assert(dash_voltage_state(251.1f, &limits, 1) == 1 && dash_voltage_state(251, &limits, 1) == 0);
    assert(dash_voltage_state(NAN, &limits, -1) == 0);
    puts("PASS: voltage limits do not flicker");

    assert(dash_lit_ticks(NAN, &limits) == 0 && dash_lit_ticks(0, &limits) == 0);
    assert(dash_lit_ticks(3, &limits) == 1 && dash_lit_ticks(2267, &limits) == 5);
    assert(dash_lit_ticks(-17250, &limits) == 35 && dash_lit_ticks(1e6f, &limits) == 35);
    puts("PASS: scale");

    const int start = 22 * 60, end = 7 * 60;
    assert(!dash_is_night(start - 1, start, end) && dash_is_night(start, start, end));
    assert(dash_is_night(0, start, end) && dash_is_night(end - 1, start, end));
    assert(!dash_is_night(end, start, end));
    assert(dash_is_night(60, 0, 120) && !dash_is_night(120, 0, 120));
    assert(!dash_is_night(300, 300, 300));
    puts("PASS: night period");
    return 0;
}
