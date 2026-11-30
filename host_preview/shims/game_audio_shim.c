#include "apps/game/game_mic.h"
#include "apps/game/game_sfx.h"
#include "apps/sound_jump/jump_mic.h"

#include <string.h>

void game_mic_start(void) {}
void game_mic_stop(void) {}
bool game_mic_prepare_stop(void) { return true; }
uint16_t game_mic_level(void) { return 0; }
bool game_mic_ready(void) { return true; }

void game_sfx_start(void) {}
void game_sfx_stop(void) {}
bool game_sfx_prepare_stop(void) { return true; }
void game_sfx_play(game_sfx_t) {}

bool sj_mic_start(void) { return true; }
void sj_mic_stop(void) {}
void sj_mic_listen(bool) {}
void sj_mic_recalibrate(void) {}
void sj_mic_sensitivity(unsigned) {}
sj_mic_snapshot_t sj_mic_snapshot(void)
{
    sj_mic_snapshot_t s;
    memset(&s, 0, sizeof(s));
    s.ready = true;
    return s;
}
