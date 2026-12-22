#include "shelly.h"

#include <math.h>
#include <stdio.h>

#include "cJSON.h"

/* A missing field means this is not the expected reply. JSON null means the
 * meter has no value, which is shown as dashes. */
static bool number(const cJSON *object, const char *name, float *value)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(object, name);
    if (cJSON_IsNull(item)) {
        *value = NAN;
        return true;
    }
    if (!cJSON_IsNumber(item) || !isfinite(item->valuedouble) || fabs(item->valuedouble) > 1e6) {
        return false;
    }
    *value = (float)item->valuedouble;
    return true;
}

bool shelly_parse_gen2(const char *json, shelly_reading_t *result)
{
    cJSON *root = cJSON_ParseWithOpts(json, NULL, true);
    shelly_reading_t reading = {.valid = true};
    bool valid = number(root, "total_act_power", &reading.total_power);
    for (int i = 0; valid && i < SHELLY_PHASES; ++i) {
        char name[16];
        shelly_phase_t *phase = &reading.phase[i];
        snprintf(name, sizeof(name), "%c_voltage", 'a' + i);
        valid = number(root, name, &phase->voltage);
        snprintf(name, sizeof(name), "%c_current", 'a' + i);
        valid = valid && number(root, name, &phase->current);
        snprintf(name, sizeof(name), "%c_act_power", 'a' + i);
        valid = valid && number(root, name, &phase->power);
    }
    cJSON_Delete(root);
    if (valid) {
        *result = reading;
    }
    return valid;
}

bool shelly_parse_gen1(const char *json, shelly_reading_t *result)
{
    cJSON *root = cJSON_ParseWithOpts(json, NULL, true);
    const cJSON *meters = cJSON_GetObjectItemCaseSensitive(root, "emeters");
    shelly_reading_t reading = {.valid = true};
    bool valid = cJSON_IsArray(meters) && cJSON_GetArraySize(meters) == SHELLY_PHASES &&
        number(root, "total_power", &reading.total_power);
    for (int i = 0; valid && i < SHELLY_PHASES; ++i) {
        const cJSON *meter = cJSON_GetArrayItem(meters, i);
        shelly_phase_t *phase = &reading.phase[i];
        valid = number(meter, "voltage", &phase->voltage) &&
            number(meter, "current", &phase->current) && number(meter, "power", &phase->power);
        if (valid && cJSON_IsFalse(cJSON_GetObjectItemCaseSensitive(meter, "is_valid"))) {
            phase->voltage = phase->current = phase->power = NAN;
            reading.total_power = NAN;
        }
    }
    cJSON_Delete(root);
    if (valid) {
        *result = reading;
    }
    return valid;
}
