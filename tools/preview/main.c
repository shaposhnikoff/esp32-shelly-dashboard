/* Renders the real UI code on the host and checks what is redrawn. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "dash_ui.h"
#include "lvgl.h"

enum { WIDTH = 1024, HEIGHT = 600 };
static lv_color_t framebuffer[WIDTH * HEIGHT];
static unsigned flushed_pixels;

static void flush(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *pixels)
{
    for (int y = area->y1; y <= area->y2; y++) {
        for (int x = area->x1; x <= area->x2; x++) {
            framebuffer[y * WIDTH + x] = *pixels++;
            flushed_pixels++;
        }
    }
    lv_disp_flush_ready(driver);
}

static unsigned show(const dash_view_t *view)
{
    flushed_pixels = 0;
    dash_ui_update(view);
    lv_refr_now(NULL);
    return flushed_pixels;
}

static void capture(const char *name)
{
    FILE *file = fopen(name, "wb");
    assert(file != NULL);
    fprintf(file, "P6\n%d %d\n255\n", WIDTH, HEIGHT);
    for (int i = 0; i < WIDTH * HEIGHT; i++) {
        lv_color32_t pixel = {.full = lv_color_to32(framebuffer[i])};
        unsigned char rgb[] = {pixel.ch.red, pixel.ch.green, pixel.ch.blue};
        if (fwrite(rgb, 1, sizeof(rgb), file) != sizeof(rgb)) {
            abort();
        }
    }
    if (fclose(file) != 0) {
        abort();
    }
}

int main(void)
{
    lv_init();
    static lv_color_t buffer[WIDTH * 40];
    static lv_disp_draw_buf_t draw_buffer;
    lv_disp_draw_buf_init(&draw_buffer, buffer, NULL, WIDTH * 40);
    static lv_disp_drv_t driver;
    lv_disp_drv_init(&driver);
    driver.hor_res = WIDTH;
    driver.ver_res = HEIGHT;
    driver.flush_cb = flush;
    driver.draw_buf = &draw_buffer;
    lv_disp_drv_register(&driver);

    const dash_limits_t limits = {.voltage_min = 207, .voltage_max = 253, .max_power = 17250};
    dash_ui_init(&limits);
    const shelly_reading_t normal = {.valid = true, .total_power = 2267,
        .phase = {{231.4f, 6.82f, 1512}, {228.9f, 2.41f, 487}, {234.0f, 1.36f, 268}}};
    shelly_reading_t low = normal;
    low.phase[2] = (shelly_phase_t){187.2f, 1.36f, 214};
    low.total_power = 2213;

    dash_view_t view = {.reading = normal};
    show(&view);
    capture("day-normal.ppm");
    assert(show(&view) == 0);
    puts("PASS: an unchanged reading redraws nothing");
    view.reading.phase[1].current = 2.42f;
    unsigned pixels = show(&view);
    assert(pixels > 0 && pixels < 20000);
    puts("PASS: one changed value redraws only its own area");

    view.reading = low;
    show(&view);
    capture("day-voltage.ppm");
    view.link = DASH_LINK_NO_SHELLY;
    show(&view);
    capture("day-offline.ppm");
    view.night = true;
    show(&view);
    capture("night-offline.ppm");
    view.link = DASH_LINK_OK;
    show(&view);
    capture("night-voltage.ppm");
    view.reading = normal;
    show(&view);
    capture("night-normal.ppm");

    /* A real reading from the meter. */
    view.night = false;
    view.reading = (shelly_reading_t){.valid = true, .total_power = 1006.782f,
        .phase = {{226.1f, 3.129f, 464.7f}, {229.8f, 1.749f, 400.9f}, {206.9f, 1.135f, 141.2f}}};
    show(&view);
    capture("real.ppm");

    /* The widest values: every phase overloaded, exporting or out of range. */
    view.night = false;
    view.reading = (shelly_reading_t){.valid = true, .total_power = -23456,
        .phase = {{258.8f, 100.25f, 23456}, {259.9f, 44.44f, -9984}, {188.8f, 38.88f, 9888}}};
    show(&view);
    capture("extreme.ppm");
    view.reading.phase[0].voltage = view.reading.phase[1].voltage = 230;
    view.reading.phase[2].voltage = 260;
    view.reading.total_power = 9999;
    show(&view);
    capture("extreme-high.ppm");
    puts("PASS: frames rendered");
    return 0;
}
