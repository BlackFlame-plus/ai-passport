#include "character_catalog.h"

#include <stddef.h>
#include <string.h>

static const character_action_desc_t k_actions[CHARACTER_ACTION_COUNT] = {
    {CHARACTER_ACTION_WAVE, "wave", CHARACTER_PLAY_HOLD, true, CHARACTER_ACTION_IDLE},
    {CHARACTER_ACTION_ARMSDOWN, "armsdown", CHARACTER_PLAY_HOLD, true, CHARACTER_ACTION_NONE},
    {CHARACTER_ACTION_OPEN, "open", CHARACTER_PLAY_HOLD, true, CHARACTER_ACTION_NONE},
    {CHARACTER_ACTION_IDLE, "idle", CHARACTER_PLAY_LOOP, true, CHARACTER_ACTION_ARMSDOWN},
    {CHARACTER_ACTION_SILHOUETTE, "silhouette", CHARACTER_PLAY_HOLD, true, CHARACTER_ACTION_NONE},
};

/* Home notifies events. The catalog, not the screen, chooses the action. */
static const character_action_id_t k_events[CHARACTER_EVENT_COUNT] = {
    CHARACTER_ACTION_WAVE,  /* enter-home greet, single-frame hold */
    CHARACTER_ACTION_IDLE,  /* idle */
    CHARACTER_ACTION_IDLE,  /* weather updating */
    CHARACTER_ACTION_IDLE,  /* offline */
    CHARACTER_ACTION_IDLE,  /* no network */
};

const character_action_desc_t *character_catalog_action(character_action_id_t id)
{
    if (id >= CHARACTER_ACTION_COUNT) return NULL;
    return &k_actions[id];
}

character_action_id_t character_catalog_id_from_name(const char *name)
{
    if (!name) return CHARACTER_ACTION_NONE;
    for (int i = 0; i < CHARACTER_ACTION_COUNT; ++i) {
        if (strcmp(k_actions[i].name, name) == 0) return k_actions[i].id;
    }
    return CHARACTER_ACTION_NONE;
}

character_action_id_t character_catalog_event_action(character_event_t event)
{
    if (event >= CHARACTER_EVENT_COUNT) return CHARACTER_ACTION_NONE;
    return k_events[event];
}

character_action_id_t character_catalog_fallback(character_action_id_t current, uint32_t seen_mask)
{
    const character_action_desc_t *desc = character_catalog_action(current);
    if (desc && desc->fallback != CHARACTER_ACTION_NONE &&
        (seen_mask & (1u << desc->fallback)) == 0) {
        return desc->fallback;
    }
    const character_action_id_t chain[] = {
        CHARACTER_ACTION_IDLE,
        CHARACTER_ACTION_ARMSDOWN,
        CHARACTER_ACTION_SILHOUETTE,
    };
    for (size_t i = 0; i < sizeof(chain) / sizeof(chain[0]); ++i) {
        if (chain[i] != current && (seen_mask & (1u << chain[i])) == 0) return chain[i];
    }
    return CHARACTER_ACTION_NONE;
}
