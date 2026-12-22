#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    char ssid[33];
    char password[65];
    char host[254];
    bool gen1; /* older Shelly 3EM instead of Shelly Pro 3EM */
    int poll_seconds;
    int stale_seconds;
    int breaker_amps;
    int voltage_min;
    int voltage_max;
    int brightness_day;
    int brightness_night;
    int night_start; /* minutes after local midnight */
    int night_end;
} dash_settings_t;

enum { SETTINGS_BLOB_SIZE = 4096 };

/* Reads the block written by the web flasher (web/settings.js):
 * "DASHCFG1", JSON length and CRC-32 as little-endian uint32, then the JSON. */
bool settings_parse(const uint8_t *blob, size_t size, dash_settings_t *result);
/* Settings compiled in from TOML, or for a web build the block in flash.
 * NULL when a web build has no valid block. */
const dash_settings_t *settings_load(void);
