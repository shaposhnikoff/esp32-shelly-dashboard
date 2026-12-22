#pragma once

#include <stdbool.h>
#include <time.h>

void network_time_start(const char *ssid, const char *password);
bool network_time_local(struct tm *result);
