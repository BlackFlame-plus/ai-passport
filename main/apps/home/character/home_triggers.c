#include "home_triggers.h"

#include <string.h>

static character_event_t ambient_event(const home_trigger_input_t *in)
{
    if (!in->wifi_connected) return CHARACTER_EVENT_NO_NETWORK;
    if (in->weather_fetching) return CHARACTER_EVENT_WEATHER_UPDATING;
    if (in->weather_offline) return CHARACTER_EVENT_OFFLINE;
    return CHARACTER_EVENT_IDLE;
}

void home_trigger_reset(home_trigger_t *trigger, bool profile_empty, uint32_t now_ms)
{
    memset(trigger, 0, sizeof(*trigger));
    trigger->empty = profile_empty;
    trigger->greet_started_ms = now_ms;
    trigger->ambient = CHARACTER_EVENT_IDLE;
}

home_trigger_output_t home_trigger_step(home_trigger_t *trigger, const home_trigger_input_t *in,
                                        uint32_t now_ms)
{
    home_trigger_output_t out;
    memset(&out, 0, sizeof(out));
    out.event = CHARACTER_EVENT_IDLE;
    if (in->profile_empty) {
        trigger->empty = true;
        trigger->greet_sent = false;
        trigger->have_ambient = false;
        out.show_silhouette = true;
        out.animate = false;
        return out;
    }
    if (trigger->empty) {
        trigger->empty = false;
        trigger->greet_sent = false;
        trigger->have_ambient = false;
        trigger->greet_started_ms = now_ms;
    }
    out.show_silhouette = false;
    out.animate = true;
    const bool in_greet = (uint32_t)(now_ms - trigger->greet_started_ms) < HOME_GREET_MS;
    if (in_greet) {
        if (!trigger->greet_sent) {
            trigger->greet_sent = true;
            out.notify = true;
            out.event = CHARACTER_EVENT_ENTER;
        }
        return out;
    }
    const character_event_t ambient = ambient_event(in);
    if (!trigger->have_ambient || trigger->ambient != ambient) {
        trigger->have_ambient = true;
        trigger->ambient = ambient;
        out.notify = true;
        out.event = ambient;
    }
    return out;
}
