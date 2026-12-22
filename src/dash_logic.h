#pragma once
/* What the screen says, separate from how LVGL draws it. */

#include <stdbool.h>
#include <stddef.h>

#include "shelly.h"

enum { DASH_TICKS = 35, DASH_HYSTERESIS = 2 };

typedef enum {
    DASH_LINK_OK,
    DASH_LINK_NO_WIFI,
    DASH_LINK_NO_SHELLY,
    DASH_LINK_NO_SETTINGS,
} dash_link_t;

typedef struct {
    float voltage_min;
    float voltage_max;
    float max_power; /* watts at the end of the scale */
} dash_limits_t;

/* Writes the number and returns its unit. Watts up to four digits, kilowatts
 * beyond that and for negative values that would not fit. NAN gives dashes. */
const char *dash_power(char *text, size_t size, float watts, int dashes);
void dash_voltage(char *text, size_t size, float volts);
void dash_current(char *text, size_t size, float amps);
/* -1 below the range, 1 above it, 0 inside it or unknown. A warning ends only
 * DASH_HYSTERESIS volts inside the range, so it does not flicker at the limit. */
int dash_voltage_state(float volts, const dash_limits_t *limits, int previous);
/* Returns true when the header is a warning. */
bool dash_header(char *text, size_t size, dash_link_t link,
                 const int states[SHELLY_PHASES]);
int dash_lit_ticks(float watts, const dash_limits_t *limits);
/* All times are minutes after local midnight; the night may cross midnight. */
bool dash_is_night(int now, int start, int end);
