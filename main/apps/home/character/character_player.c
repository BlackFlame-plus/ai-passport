#include "character_player.h"

static bool usable(const character_player_t *player, character_action_id_t id)
{
    if (!player->pack || id >= CHARACTER_ACTION_COUNT) return false;
    if (player->failed_mask & (1u << id)) return false;
    const character_action_frames_t *action = &player->pack->actions[id];
    if (!action->count) return false;
    const character_frame_t *frame = &action->frames[0];
    return frame->png != NULL || frame->raw != NULL;
}

static character_action_id_t resolve_action(const character_player_t *player, character_action_id_t start)
{
    uint32_t seen = 0;
    character_action_id_t id = start;
    for (int step = 0; step < 8 && id != CHARACTER_ACTION_NONE; ++step) {
        if (id >= CHARACTER_ACTION_COUNT || (seen & (1u << id))) break;
        seen |= 1u << id;
        if (usable(player, id)) return id;
        id = character_catalog_fallback(id, seen | player->failed_mask);
    }
    return CHARACTER_ACTION_NONE;
}

static bool interruptible(const character_player_t *player, character_action_id_t id)
{
    const character_action_desc_t *desc = character_catalog_action(id);
    if (!desc || !desc->interruptible) return false;
    if (player->noninterrupt_mask & (1u << id)) return false;
    return true;
}

static void begin_action(character_player_t *player, character_action_id_t requested)
{
    player->requested = requested;
    player->shown = resolve_action(player, requested);
    player->frame = 0;
    player->elapsed_ms = 0;
    player->started = true;
}

void character_player_init(character_player_t *player, const character_pack_t *pack)
{
    player->pack = pack;
    player->empty = false;
    player->started = false;
    player->requested = CHARACTER_ACTION_NONE;
    player->shown = CHARACTER_ACTION_NONE;
    player->frame = 0;
    player->elapsed_ms = 0;
    player->failed_mask = 0;
    player->noninterrupt_mask = 0;
}

void character_player_set_empty(character_player_t *player, bool empty)
{
    if (player->empty == empty && (empty || player->started)) {
        if (empty) return;
    }
    player->empty = empty;
    if (empty) begin_action(player, CHARACTER_ACTION_SILHOUETTE);
}

void character_player_notify(character_player_t *player, character_event_t event)
{
    if (!player->pack || player->empty) return;
    if (player->started && player->shown != CHARACTER_ACTION_NONE &&
        !interruptible(player, player->shown)) {
        return;
    }
    begin_action(player, character_catalog_event_action(event));
}

bool character_player_tick(character_player_t *player, uint32_t dt_ms)
{
    if (!player->pack || player->empty || !player->started || player->shown == CHARACTER_ACTION_NONE)
        return false;
    const character_action_desc_t *desc = character_catalog_action(player->shown);
    if (!desc || desc->play == CHARACTER_PLAY_HOLD) return false;
    const character_action_frames_t *frames = &player->pack->actions[player->shown];
    if (!frames->count || player->frame >= frames->count) return false;

    player->elapsed_ms += dt_ms;
    bool changed = false;
    for (int guard = 0; guard < 8; ++guard) {
        uint16_t duration = frames->frames[player->frame].duration_ms;
        if (duration == 0 || player->elapsed_ms < duration) break;
        player->elapsed_ms -= duration;
        if (desc->play == CHARACTER_PLAY_LOOP) {
            player->frame = (uint8_t)((player->frame + 1) % frames->count);
            changed = true;
            continue;
        }
        character_action_id_t next = desc->fallback != CHARACTER_ACTION_NONE
                                         ? desc->fallback
                                         : CHARACTER_ACTION_IDLE;
        begin_action(player, next);
        return true;
    }
    return changed;
}

const character_frame_t *character_player_frame(const character_player_t *player)
{
    if (!player->pack || !player->started || player->shown >= CHARACTER_ACTION_COUNT) return NULL;
    const character_action_frames_t *action = &player->pack->actions[player->shown];
    if (player->frame >= action->count) return NULL;
    return &action->frames[player->frame];
}

void character_player_reject_shown(character_player_t *player)
{
    if (player->shown < CHARACTER_ACTION_COUNT) player->failed_mask |= 1u << player->shown;
    character_action_id_t next = character_catalog_fallback(player->shown, player->failed_mask);
    begin_action(player, next == CHARACTER_ACTION_NONE ? CHARACTER_ACTION_SILHOUETTE : next);
}

void character_player_placement(const character_player_t *player, int *x, int *y)
{
    const character_frame_t *frame = character_player_frame(player);
    if (!frame || !player->pack) {
        *x = 0;
        *y = 0;
        return;
    }
    character_placement(player->pack->anchor_x, player->pack->anchor_y, frame->foot_x, frame->foot_y, x, y);
}
