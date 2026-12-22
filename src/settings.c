#include "settings.h"

#include "dash_config.h"
#include "esp_log.h"

static const char *TAG = "settings";

#if DASH_WEB_BUILD
#include "esp_partition.h"

const dash_settings_t *settings_load(void)
{
    static dash_settings_t settings;
    static uint8_t blob[SETTINGS_BLOB_SIZE];
    const esp_partition_t *partition =
        esp_partition_find_first((esp_partition_type_t)0x40, (esp_partition_subtype_t)0, "config");
    if (partition == NULL || esp_partition_read(partition, 0, blob, sizeof(blob)) != ESP_OK ||
        !settings_parse(blob, sizeof(blob), &settings)) {
        ESP_LOGW(TAG, "No valid settings in flash; write them with the web flasher");
        return NULL;
    }
    ESP_LOGI(TAG, "Settings loaded from flash");
    return &settings;
}
#else
const dash_settings_t *settings_load(void)
{
    static const dash_settings_t settings = {
        .ssid = DASH_WIFI_SSID,
        .password = DASH_WIFI_PASSWORD,
        .host = DASH_SHELLY_HOST,
        .gen1 = DASH_SHELLY_GEN1,
        .poll_seconds = DASH_POLL_SECONDS,
        .stale_seconds = DASH_STALE_SECONDS,
        .breaker_amps = DASH_BREAKER_AMPS,
        .voltage_min = DASH_VOLTAGE_MIN,
        .voltage_max = DASH_VOLTAGE_MAX,
        .brightness_day = DASH_BRIGHTNESS_DAY,
        .brightness_night = DASH_BRIGHTNESS_NIGHT,
        .night_start = DASH_NIGHT_START,
        .night_end = DASH_NIGHT_END,
    };
    ESP_LOGI(TAG, "Settings compiled in from TOML");
    return &settings;
}
#endif
