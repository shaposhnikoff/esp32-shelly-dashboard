#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "settings.h"

int main(int count, char **arguments)
{
    assert(count == 2);
    static uint8_t blob[SETTINGS_BLOB_SIZE], broken[SETTINGS_BLOB_SIZE];
    FILE *file = fopen(arguments[1], "rb");
    assert(file != NULL && fread(blob, 1, sizeof(blob), file) == sizeof(blob));
    fclose(file);

    dash_settings_t settings = {0};
    assert(settings_parse(blob, sizeof(blob), &settings));
    assert(strcmp(settings.ssid, "Дача 2") == 0 && strcmp(settings.password, "correct horse") == 0);
    assert(strcmp(settings.host, "192.168.10.69") == 0 && !settings.gen1);
    assert(settings.poll_seconds == 2 && settings.stale_seconds == 10 && settings.breaker_amps == 25);
    assert(settings.voltage_min == 207 && settings.voltage_max == 253);
    assert(settings.brightness_day == 80 && settings.brightness_night == 20);
    assert(settings.night_start == 1320 && settings.night_end == 420);
    puts("PASS: the firmware reads the block written by the web page");

    settings.breaker_amps = 7;
    memset(broken, 0xFF, sizeof(broken));
    assert(!settings_parse(broken, sizeof(broken), &settings));
    memcpy(broken, blob, sizeof(blob));
    broken[30] ^= 1;
    assert(!settings_parse(broken, sizeof(broken), &settings));
    memcpy(broken, blob, sizeof(blob));
    memset(broken + 8, 0xFF, 4);
    assert(!settings_parse(broken, sizeof(broken), &settings));
    assert(!settings_parse(blob, 15, &settings) && settings.breaker_amps == 7);
    puts("PASS: empty, damaged and truncated blocks are rejected");
    return 0;
}
