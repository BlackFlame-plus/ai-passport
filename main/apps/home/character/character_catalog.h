#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Shared action catalog. No pixels, no pack files, no screen coordinates.
 * A future character reuses these ids. Add an id only when a new action or
 * trigger exists, not when a new sprite is drawn.
 */

typedef enum {
    CHARACTER_ACTION_WAVE = 0,
    CHARACTER_ACTION_ARMSDOWN,
    CHARACTER_ACTION_OPEN,
    CHARACTER_ACTION_IDLE,
    CHARACTER_ACTION_SILHOUETTE,
    CHARACTER_ACTION_COUNT,
    CHARACTER_ACTION_NONE = 255
} character_action_id_t;

typedef enum {
    CHARACTER_PLAY_HOLD = 0,
    CHARACTER_PLAY_LOOP,
    CHARACTER_PLAY_ONESHOT
} character_play_t;

typedef enum {
    CHARACTER_EVENT_ENTER = 0,
    CHARACTER_EVENT_IDLE,
    CHARACTER_EVENT_WEATHER_UPDATING,
    CHARACTER_EVENT_OFFLINE,
    CHARACTER_EVENT_NO_NETWORK,
    CHARACTER_EVENT_COUNT
} character_event_t;

typedef struct {
    character_action_id_t id;
    const char *name;
    character_play_t play;
    bool interruptible;
    character_action_id_t fallback; /* CHARACTER_ACTION_NONE if the pack does not declare one */
} character_action_desc_t;

const character_action_desc_t *character_catalog_action(character_action_id_t id);
character_action_id_t character_catalog_id_from_name(const char *name);
character_action_id_t character_catalog_event_action(character_event_t event);

/* Next step of: current -> declared fallback -> idle -> armsdown -> silhouette.
 * `seen_mask` bits are action ids already considered. Returns CHARACTER_ACTION_NONE
 * when the chain is exhausted.
 */
character_action_id_t character_catalog_fallback(character_action_id_t current, uint32_t seen_mask);

#ifdef __cplusplus
}
#endif
