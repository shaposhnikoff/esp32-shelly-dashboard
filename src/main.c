#include <assert.h>
#include <stdint.h>
#include <time.h>

#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_ops.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"

#include "board.h"
#include "dash_ui.h"
#include "network_time.h"
#include "settings.h"
#include "shelly.h"

static void flush_display(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *pixels)
{
    ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(board_panel(), area->x1, area->y1,
                                            area->x2 + 1, area->y2 + 1, pixels));
    lv_disp_flush_ready(driver);
}

static void tick(void *argument)
{
    (void)argument;
    lv_tick_inc(2);
}

static bool night_now(const dash_settings_t *settings)
{
    struct tm local;
    return network_time_local(&local) &&
        dash_is_night(local.tm_hour * 60 + local.tm_min, settings->night_start, settings->night_end);
}

static dash_view_t current_view(const dash_settings_t *settings)
{
    dash_view_t view = {.reading = shelly_read(), .night = night_now(settings)};
    wifi_ap_record_t access_point;
    if (view.reading.valid) {
        view.link = DASH_LINK_OK;
    } else if (esp_wifi_sta_get_ap_info(&access_point) == ESP_OK) {
        view.link = DASH_LINK_NO_SHELLY;
    } else {
        view.link = DASH_LINK_NO_WIFI;
    }
    return view;
}

void app_main(void)
{
    const dash_settings_t *settings = settings_load();
    ESP_ERROR_CHECK(board_init(settings != NULL ? settings->brightness_day : 80));
    lv_init();
    static lv_disp_draw_buf_t draw_buffer;
    size_t pixels = (size_t)board_width() * 40;
    lv_color_t *buffer = heap_caps_malloc(pixels * sizeof(lv_color_t),
                                          MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    assert(buffer != NULL);
    lv_disp_draw_buf_init(&draw_buffer, buffer, NULL, pixels);
    static lv_disp_drv_t driver;
    lv_disp_drv_init(&driver);
    driver.hor_res = board_width();
    driver.ver_res = board_height();
    driver.flush_cb = flush_display;
    driver.draw_buf = &draw_buffer;
    lv_disp_drv_register(&driver);

    const esp_timer_create_args_t tick_args = {
        .callback = tick,
        .name = "lvgl_tick",
    };
    esp_timer_handle_t tick_timer;
    ESP_ERROR_CHECK(esp_timer_create(&tick_args, &tick_timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(tick_timer, 2000));
    const dash_limits_t limits = {
        .voltage_min = settings != NULL ? settings->voltage_min : 207,
        .voltage_max = settings != NULL ? settings->voltage_max : 253,
        .max_power = 3.0f * 230.0f * (settings != NULL ? settings->breaker_amps : 25),
    };
    dash_ui_init(&limits);
    dash_ui_update(&(dash_view_t){
        .link = settings != NULL ? DASH_LINK_NO_WIFI : DASH_LINK_NO_SETTINGS,
    });
    if (settings != NULL) {
        network_time_start(settings->ssid, settings->password);
        shelly_start(settings);
    }
    bool night = false;
    int64_t last_update = -1000000;
    while (true) {
        int64_t now = esp_timer_get_time();
        if (settings != NULL && now - last_update >= 250000) {
            dash_view_t view = current_view(settings);
            dash_ui_update(&view);
            if (view.night != night) {
                night = view.night;
                board_set_brightness(night ? settings->brightness_night
                                           : settings->brightness_day);
            }
            last_update = now;
        }
        uint32_t delay = lv_timer_handler();
        if (delay > 10) {
            delay = 10;
        }
        vTaskDelay(pdMS_TO_TICKS(delay > 0 ? delay : 1));
    }
}
