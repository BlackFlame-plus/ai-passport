#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "character_catalog.h"
#include "home_layout.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Home only reports what happened. It does not choose sprites. */

typedef struct {
    bool profile_empty;
    bool wifi_connected;
    bool weather_fetching;
    bool weather_offline;
} home_trigger_input_t;

typedef struct {
    bool show_silhouette;
    bool animate;
    bool notify;
    character_event_t event;
} home_trigger_output_t;

typedef struct {
    bool empty;
    bool greet_sent;
    uint32_t greet_started_ms;
    bool have_ambient;
    character_event_t ambient;
} home_trigger_t;

void home_trigger_reset(home_trigger_t *trigger, bool profile_empty, uint32_t now_ms);
home_trigger_output_t home_trigger_step(home_trigger_t *trigger, const home_trigger_input_t *in,
                                        uint32_t now_ms);

#ifdef __cplusplus
}
#endif
