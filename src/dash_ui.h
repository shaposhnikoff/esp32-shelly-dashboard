#pragma once
#include <stdbool.h>

#include "dash_logic.h"

typedef struct {
    dash_link_t link;
    shelly_reading_t reading; /* ignored unless link is DASH_LINK_OK */
    bool night;
} dash_view_t;

void dash_ui_init(const dash_limits_t *limits);
/* Redraws only what differs from the previous call. */
void dash_ui_update(const dash_view_t *view);
