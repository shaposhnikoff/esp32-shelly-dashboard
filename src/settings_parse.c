#include "settings.h"

#include <math.h>
#include <string.h>

#include "cJSON.h"

enum { HEADER_SIZE = 16 };

static uint32_t read_u32(const uint8_t *data)
{
    return data[0] | (uint32_t)data[1] << 8 | (uint32_t)data[2] << 16 | (uint32_t)data[3] << 24;
}

static uint32_t crc32(const uint8_t *data, size_t size)
{
    uint32_t crc = UINT32_MAX;
    while (size-- > 0) {
        crc ^= *data++;
        for (int bit = 0; bit < 8; ++bit) {
            crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320u : 0);
        }
    }
    return ~crc;
}

static bool text(const cJSON *root, const char *name, char *value, size_t size, size_t minimum)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(root, name);
    if (!cJSON_IsString(item)) {
        return false;
    }
    size_t length = strlen(item->valuestring);
    if (length < minimum || length >= size) {
        return false;
    }
    memcpy(value, item->valuestring, length + 1);
    return true;
}

static bool integer(const cJSON *root, const char *name, int minimum, int maximum, int *value)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(root, name);
    if (!cJSON_IsNumber(item) || !(item->valuedouble >= minimum && item->valuedouble <= maximum) ||
        floor(item->valuedouble) != item->valuedouble) {
        return false;
    }
    *value = (int)item->valuedouble;
    return true;
}

static bool parse_json(const cJSON *root, dash_settings_t *out)
{
    char model[8];
    if (!text(root, "ssid", out->ssid, sizeof(out->ssid), 1) ||
        !text(root, "password", out->password, sizeof(out->password), 0) ||
        !text(root, "host", out->host, sizeof(out->host), 1) ||
        !text(root, "model", model, sizeof(model), 1)) {
        return false;
    }
    out->gen1 = strcmp(model, "3em") == 0;
    return (out->gen1 || strcmp(model, "pro3em") == 0) &&
        integer(root, "poll_seconds", 1, 60, &out->poll_seconds) &&
        integer(root, "stale_after_seconds", 3, 600, &out->stale_seconds) &&
        out->stale_seconds > out->poll_seconds &&
        integer(root, "breaker_amps", 6, 125, &out->breaker_amps) &&
        integer(root, "voltage_min", 100, 300, &out->voltage_min) &&
        integer(root, "voltage_max", 100, 300, &out->voltage_max) &&
        out->voltage_min < out->voltage_max &&
        integer(root, "brightness_day", 0, 100, &out->brightness_day) &&
        integer(root, "brightness_night", 0, 100, &out->brightness_night) &&
        integer(root, "night_start", 0, 1439, &out->night_start) &&
        integer(root, "night_end", 0, 1439, &out->night_end);
}

bool settings_parse(const uint8_t *blob, size_t size, dash_settings_t *result)
{
    if (size < HEADER_SIZE || memcmp(blob, "DASHCFG1", 8) != 0) {
        return false;
    }
    size_t length = read_u32(blob + 8);
    if (length > size - HEADER_SIZE || crc32(blob + HEADER_SIZE, length) != read_u32(blob + 12)) {
        return false;
    }
    cJSON *root = cJSON_ParseWithLength((const char *)blob + HEADER_SIZE, length);
    dash_settings_t settings = {0};
    bool valid = parse_json(root, &settings);
    cJSON_Delete(root);
    if (valid) {
        *result = settings;
    }
    return valid;
}
