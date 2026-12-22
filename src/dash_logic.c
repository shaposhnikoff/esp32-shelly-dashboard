#include "dash_logic.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static void write_dashes(char *text, size_t size, int count)
{
    text[0] = 0;
    for (int i = 0; i < count; ++i) {
        size_t used = strlen(text);
        snprintf(text + used, size - used, "–");
    }
}

const char *dash_power(char *text, size_t size, float watts, int dashes)
{
    if (isnan(watts)) {
        write_dashes(text, size, dashes);
        return "Вт";
    }
    long rounded = lroundf(watts);
    if (rounded > -1000 && rounded < 10000) {
        snprintf(text, size, "%ld", rounded);
        return "Вт";
    }
    double kilowatts = watts / 1000.0;
    int decimals = fabs(kilowatts) < 9.995 ? 2 : fabs(kilowatts) < 99.95 ? 1 : 0;
    snprintf(text, size, "%.*f", decimals, kilowatts);
    return "кВт";
}

void dash_voltage(char *text, size_t size, float volts)
{
    if (isnan(volts)) {
        write_dashes(text, size, 3);
    } else {
        snprintf(text, size, "%.1f", (double)volts);
    }
}

void dash_current(char *text, size_t size, float amps)
{
    if (isnan(amps)) {
        write_dashes(text, size, 3);
    } else {
        snprintf(text, size, "%.*f", fabsf(amps) < 99.995f ? 2 : 1, (double)amps);
    }
}

int dash_voltage_state(float volts, const dash_limits_t *limits, int previous)
{
    if (isnan(volts)) {
        return 0;
    }
    if (volts < limits->voltage_min + (previous < 0 ? DASH_HYSTERESIS : 0)) {
        return -1;
    }
    return volts > limits->voltage_max - (previous > 0 ? DASH_HYSTERESIS : 0) ? 1 : 0;
}

bool dash_header(char *text, size_t size, dash_link_t link,
                 const int states[SHELLY_PHASES])
{
    if (link != DASH_LINK_OK) {
        snprintf(text, size, "%s",
                 link == DASH_LINK_NO_SETTINGS ? "НУЖНА НАСТРОЙКА"
                 : link == DASH_LINK_NO_WIFI   ? "НЕТ СВЯЗИ С WI-FI"
                                               : "НЕТ СВЯЗИ С SHELLY");
        return true;
    }
    int count = 0, state = 0;
    char phases[16] = "";
    for (int i = 0; i < SHELLY_PHASES; ++i) {
        if (states[i] == 0) {
            continue;
        }
        size_t used = strlen(phases);
        snprintf(phases + used, sizeof(phases) - used, "%sL%d", count ? ", " : "", i + 1);
        state = states[i];
        ++count;
    }
    if (count == 0) {
        snprintf(text, size, "ОБЩАЯ МОЩНОСТЬ");
        return false;
    }
    /* Several phases do not fit beside the adjective. */
    const char *prefix = count > 1 ? "" : state < 0 ? "НИЗКОЕ " : "ВЫСОКОЕ ";
    snprintf(text, size, "%sНАПРЯЖЕНИЕ %s", prefix, phases);
    return true;
}

int dash_lit_ticks(float watts, const dash_limits_t *limits)
{
    float load = fabsf(watts);
    if (isnan(load) || load < 0.5f) {
        return 0;
    }
    float ticks = roundf(load / limits->max_power * DASH_TICKS);
    return ticks < 1 ? 1 : ticks > DASH_TICKS ? DASH_TICKS : (int)ticks;
}

bool dash_is_night(int now, int start, int end)
{
    if (start <= end) {
        return now >= start && now < end;
    }
    return now >= start || now < end;
}
