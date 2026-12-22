#include "shelly.h"

#include <stdlib.h>
#include <string.h>

#include "dash_config.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#if DASH_SHELLY_GEN1
#define SHELLY_URL "http://" DASH_SHELLY_HOST "/status"
#define shelly_parse shelly_parse_gen1
#else
#define SHELLY_URL "http://" DASH_SHELLY_HOST "/rpc/EM.GetStatus?id=0"
#define shelly_parse shelly_parse_gen2
#endif

static const char *TAG = "shelly";
static portMUX_TYPE reading_lock = portMUX_INITIALIZER_UNLOCKED;
static shelly_reading_t latest;
static int64_t latest_at;

typedef struct {
    char json[4096];
    size_t used;
    bool overflow;
} response_t;

static response_t response; /* used by the worker task only */

static esp_err_t receive(esp_http_client_event_t *event)
{
    if (event->event_id == HTTP_EVENT_ON_DATA) {
        if ((size_t)event->data_len >= sizeof(response.json) - response.used) {
            response.overflow = true;
            return ESP_OK;
        }
        memcpy(response.json + response.used, event->data, event->data_len);
        response.used += event->data_len;
        response.json[response.used] = 0;
    }
    return ESP_OK;
}

static bool fetch(esp_http_client_handle_t client, shelly_reading_t *reading)
{
    response.used = 0;
    response.json[0] = 0;
    response.overflow = false;
    esp_err_t error = esp_http_client_perform(client);
    if (error != ESP_OK) {
        ESP_LOGW(TAG, "Request failed: %s", esp_err_to_name(error));
        return false;
    }
    int status = esp_http_client_get_status_code(client);
    if (status != 200) {
        ESP_LOGW(TAG, "HTTP %d%s", status, status == 401 ? ": turn off the Shelly password" : "");
        return false;
    }
    if (response.overflow || !shelly_parse(response.json, reading)) {
        ESP_LOGW(TAG, "Unexpected reply; check shelly.model");
        return false;
    }
    return true;
}

static void shelly_worker(void *argument)
{
    (void)argument;
    const esp_http_client_config_t config = {
        .url = SHELLY_URL,
        .timeout_ms = 3000,
        .event_handler = receive,
        .keep_alive_enable = true,
    };
    esp_http_client_handle_t client = NULL;
    bool connected = false;
    while (true) {
        wifi_ap_record_t access_point;
        if (esp_wifi_sta_get_ap_info(&access_point) == ESP_OK) {
            if (client == NULL) {
                client = esp_http_client_init(&config);
            }
            shelly_reading_t reading;
            bool ok = client != NULL && fetch(client, &reading);
            if (ok) {
                portENTER_CRITICAL(&reading_lock);
                latest = reading;
                latest_at = esp_timer_get_time();
                portEXIT_CRITICAL(&reading_lock);
                if (!connected) {
                    ESP_LOGI(TAG, "Shelly connected");
                }
            } else if (client != NULL) {
                esp_http_client_cleanup(client); /* next attempt opens a new connection */
                client = NULL;
            }
            connected = ok;
        }
        vTaskDelay(pdMS_TO_TICKS(DASH_POLL_SECONDS * 1000));
    }
}

void shelly_start(void)
{
    if (xTaskCreate(shelly_worker, "shelly", 6144, NULL, 3, NULL) != pdPASS) {
        abort();
    }
}

shelly_reading_t shelly_read(void)
{
    portENTER_CRITICAL(&reading_lock);
    shelly_reading_t reading = latest;
    int64_t at = latest_at;
    portEXIT_CRITICAL(&reading_lock);
    if (esp_timer_get_time() - at > (int64_t)DASH_STALE_SECONDS * 1000000) {
        reading.valid = false;
    }
    return reading;
}
