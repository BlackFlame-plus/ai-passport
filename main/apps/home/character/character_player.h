#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "character_pack.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const character_pack_t *pack;
    bool empty;
    bool started;
    character_action_id_t requested;
    character_action_id_t shown;
    uint8_t frame;
    uint32_t elapsed_ms;
    uint32_t failed_mask;
    /* Firmware leaves this zero. Tests set a bit to force an action to ignore events. */
    uint32_t noninterrupt_mask;
} character_player_t;

void character_player_init(character_player_t *player, const character_pack_t *pack);
void character_player_set_empty(character_player_t *player, bool empty);
void character_player_notify(character_player_t *player, character_event_t event);
/* Advance a loop or a oneshot. Returns true when the visible frame changes.
 * An empty profile never advances.
 */
bool character_player_tick(character_player_t *player, uint32_t dt_ms);
const character_frame_t *character_player_frame(const character_player_t *player);
void character_player_reject_shown(character_player_t *player);
void character_player_placement(const character_player_t *player, int *x, int *y);

#ifdef __cplusplus
}
#endif
