#pragma once
#include <stdbool.h>

#include "settings.h"

enum { SHELLY_PHASES = 3 };

/* A value the meter did not report is NAN. */
typedef struct {
    float voltage;
    float current;
    float power;
} shelly_phase_t;

typedef struct {
    bool valid;
    shelly_phase_t phase[SHELLY_PHASES];
    float total_power;
} shelly_reading_t;

/* Gen2, Shelly Pro 3EM: GET /rpc/EM.GetStatus?id=0 */
bool shelly_parse_gen2(const char *json, shelly_reading_t *result);
/* Gen1, Shelly 3EM: GET /status */
bool shelly_parse_gen1(const char *json, shelly_reading_t *result);

/* The settings must stay valid. Call before shelly_read. */
void shelly_start(const dash_settings_t *settings);
/* Latest reading; valid is false when there is none or it is too old. */
shelly_reading_t shelly_read(void);
