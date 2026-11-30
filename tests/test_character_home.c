#include "apps/home/character/character_catalog.h"
#include "apps/home/character/character_pack.h"
#include "apps/home/character/character_player.h"
#include "apps/home/character/character_png.h"
#include "apps/home/character/home_layout.h"
#include "apps/home/character/home_triggers.h"

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *read_file(const char *path, size_t *size)
{
    FILE *file = fopen(path, "rb");
    assert(file);
    assert(fseek(file, 0, SEEK_END) == 0);
    long length = ftell(file);
    assert(length > 0);
    assert(fseek(file, 0, SEEK_SET) == 0);
    char *data = malloc((size_t)length);
    assert(data);
    assert(fread(data, 1, (size_t)length, file) == (size_t)length);
    fclose(file);
    *size = (size_t)length;
    return data;
}

static void count_alpha(const uint8_t *raw, uint16_t w, uint16_t h, bool require_opaque)
{
    const uint8_t *alpha = raw + (size_t)w * h * 2;
    int seen[256] = {0};
    int unique = 0;
    int transparent = 0;
    int opaque = 0;
    int max_a = 0;
    for (size_t i = 0; i < (size_t)w * h; ++i) {
        if (!seen[alpha[i]]) {
            seen[alpha[i]] = 1;
            unique++;
        }
        if (alpha[i] == 0) transparent++;
        if (alpha[i] == 255) opaque++;
        if (alpha[i] > max_a) max_a = alpha[i];
    }
    /* Soft alpha: far more than a 1-bit or 16-level mask. */
    assert(unique > 32);
    assert(transparent > 0);
    assert(max_a > 64);
    if (require_opaque) assert(opaque > 0);
}

static void test_catalog(void)
{
    assert(character_catalog_event_action(CHARACTER_EVENT_ENTER) == CHARACTER_ACTION_WAVE);
    assert(character_catalog_event_action(CHARACTER_EVENT_IDLE) == CHARACTER_ACTION_IDLE);
    assert(character_catalog_event_action(CHARACTER_EVENT_WEATHER_UPDATING) == CHARACTER_ACTION_IDLE);
    assert(character_catalog_event_action(CHARACTER_EVENT_OFFLINE) == CHARACTER_ACTION_IDLE);
    assert(character_catalog_event_action(CHARACTER_EVENT_NO_NETWORK) == CHARACTER_ACTION_IDLE);
    const character_action_desc_t *wave = character_catalog_action(CHARACTER_ACTION_WAVE);
    const character_action_desc_t *idle = character_catalog_action(CHARACTER_ACTION_IDLE);
    const character_action_desc_t *open = character_catalog_action(CHARACTER_ACTION_OPEN);
    const character_action_desc_t *arms = character_catalog_action(CHARACTER_ACTION_ARMSDOWN);
    assert(wave->play == CHARACTER_PLAY_HOLD && wave->interruptible && wave->fallback == CHARACTER_ACTION_IDLE);
    assert(idle->play == CHARACTER_PLAY_LOOP && idle->interruptible && idle->fallback == CHARACTER_ACTION_ARMSDOWN);
    assert(open->play == CHARACTER_PLAY_HOLD);
    assert(arms->play == CHARACTER_PLAY_HOLD && arms->fallback == CHARACTER_ACTION_NONE);
    assert(character_catalog_fallback(CHARACTER_ACTION_WAVE, 1u << CHARACTER_ACTION_WAVE) == CHARACTER_ACTION_IDLE);
    assert(character_catalog_fallback(CHARACTER_ACTION_IDLE, (1u << CHARACTER_ACTION_IDLE)) == CHARACTER_ACTION_ARMSDOWN);
    uint32_t seen = (1u << CHARACTER_ACTION_IDLE) | (1u << CHARACTER_ACTION_ARMSDOWN);
    assert(character_catalog_fallback(CHARACTER_ACTION_ARMSDOWN, seen) == CHARACTER_ACTION_SILHOUETTE);
}

static void test_pack_and_player(const char *root)
{
    char path[256];
    snprintf(path, sizeof(path), "%s/pack.json", root);
    size_t json_len = 0;
    char *json = read_file(path, &json_len);
    const char *names[] = {"wave.png", "armsdown.png", "open.png", "idle_1.png", "idle_2.png", "silhouette.png"};
    character_blob_t blobs[6];
    char *files[6];
    size_t sizes[6];
    for (int i = 0; i < 6; ++i) {
        snprintf(path, sizeof(path), "%s/%s", root, names[i]);
        files[i] = read_file(path, &sizes[i]);
        blobs[i].name = names[i];
        blobs[i].kind = CHARACTER_BLOB_PNG;
        blobs[i].data = (const uint8_t *)files[i];
        blobs[i].size = sizes[i];
    }
    character_pack_t pack;
    assert(character_pack_parse(json, json_len, blobs, 6, &pack) == 0);
    assert(strcmp(pack.id, "q-portrait-v1") == 0);
    assert(pack.anchor_x == 120 && pack.anchor_y == 202);
    assert(pack.actions[CHARACTER_ACTION_WAVE].count == 1);
    assert(pack.actions[CHARACTER_ACTION_WAVE].frames[0].width == 66);
    assert(pack.actions[CHARACTER_ACTION_WAVE].frames[0].height == 138);
    assert(pack.actions[CHARACTER_ACTION_WAVE].frames[0].foot_x == 37);
    assert(pack.actions[CHARACTER_ACTION_WAVE].frames[0].foot_y == 136);
    assert(pack.actions[CHARACTER_ACTION_OPEN].frames[0].width == 88);
    assert(pack.actions[CHARACTER_ACTION_OPEN].frames[0].foot_x == 46);
    assert(pack.actions[CHARACTER_ACTION_IDLE].count == 3);
    assert(pack.actions[CHARACTER_ACTION_IDLE].frames[0].duration_ms == 1000);
    assert(pack.actions[CHARACTER_ACTION_IDLE].frames[1].duration_ms == 700);
    assert(pack.actions[CHARACTER_ACTION_IDLE].frames[2].duration_ms == 900);
    assert(pack.actions[CHARACTER_ACTION_IDLE].frames[0].foot_x == 29);
    assert(pack.actions[CHARACTER_ACTION_IDLE].frames[2].foot_x == 30);
    assert(pack.actions[CHARACTER_ACTION_IDLE].frames[0].png == pack.actions[CHARACTER_ACTION_ARMSDOWN].frames[0].png);
    assert(pack.actions[CHARACTER_ACTION_IDLE].frames[0].png_size ==
           pack.actions[CHARACTER_ACTION_ARMSDOWN].frames[0].png_size);
    assert(strcmp(pack.actions[CHARACTER_ACTION_IDLE].frames[0].file, "armsdown.png") == 0);
    assert(strcmp(pack.actions[CHARACTER_ACTION_IDLE].frames[1].file, "idle_1.png") == 0);

    int x = 0, y = 0;
    character_placement(pack.anchor_x, pack.anchor_y, 37, 136, &x, &y);
    assert(x == 83 && y == 66);
    character_placement(pack.anchor_x, pack.anchor_y, 29, 136, &x, &y);
    assert(x == 91 && y == 66);
    character_placement(pack.anchor_x, pack.anchor_y, 30, 136, &x, &y);
    assert(x == 90 && y == 66);
    character_placement(pack.anchor_x, pack.anchor_y, 46, 136, &x, &y);
    assert(x == 74 && y == 66);
    character_placement(pack.anchor_x, pack.anchor_y, 45, 104, &x, &y);
    assert(x == 75 && y == 98);

    uint8_t *decoded = malloc(CHARACTER_FRAME_BYTES);
    assert(decoded);
    const character_frame_t *checks[] = {
        &pack.actions[CHARACTER_ACTION_WAVE].frames[0],
        &pack.actions[CHARACTER_ACTION_ARMSDOWN].frames[0],
        &pack.actions[CHARACTER_ACTION_OPEN].frames[0],
        &pack.actions[CHARACTER_ACTION_IDLE].frames[1],
        &pack.actions[CHARACTER_ACTION_IDLE].frames[2],
        &pack.actions[CHARACTER_ACTION_SILHOUETTE].frames[0],
    };
    const uint16_t expect_w[] = {66, 58, 88, 59, 59, 100};
    const uint16_t expect_h[] = {138, 138, 138, 138, 138, 95};
    for (int i = 0; i < 6; ++i) {
        uint16_t w = 0, h = 0;
        assert(character_png_decode(checks[i]->png, checks[i]->png_size, decoded, CHARACTER_FRAME_BYTES, &w, &h) == 0);
        assert(w == expect_w[i] && h == expect_h[i]);
        if (checks[i]->width) assert(checks[i]->width == w && checks[i]->height == h);
        count_alpha(decoded, w, h, i != 5);
        if (i < 5) {
            char bin_path[256];
            const char *stem = checks[i]->file;
            snprintf(bin_path, sizeof(bin_path), "%s/%.*s.rgb565a8", root, (int)(strlen(stem) - 4), stem);
            size_t bin_len = 0;
            char *bin = read_file(bin_path, &bin_len);
            assert(bin_len == (size_t)w * h * 3);
            assert(memcmp(bin, decoded, bin_len) == 0);
            free(bin);
        }
    }

    character_player_t player;
    character_player_init(&player, &pack);
    character_player_set_empty(&player, true);
    character_player_notify(&player, CHARACTER_EVENT_ENTER);
    assert(player.shown == CHARACTER_ACTION_SILHOUETTE);
    assert(!character_player_tick(&player, 5000));
    assert(player.frame == 0 && player.shown == CHARACTER_ACTION_SILHOUETTE);
    character_player_placement(&player, &x, &y);
    assert(x == 75 && y == 98);

    character_player_set_empty(&player, false);
    character_player_notify(&player, CHARACTER_EVENT_ENTER);
    assert(player.shown == CHARACTER_ACTION_WAVE);
    assert(!character_player_tick(&player, 5000));
    character_player_placement(&player, &x, &y);
    assert(x == 83 && y == 66);
    character_player_notify(&player, CHARACTER_EVENT_IDLE);
    assert(player.shown == CHARACTER_ACTION_IDLE && player.frame == 0);
    assert(!character_player_tick(&player, 999));
    assert(player.frame == 0);
    assert(character_player_tick(&player, 1));
    assert(player.frame == 1);
    character_player_placement(&player, &x, &y);
    assert(x == 91 && y == 66);
    assert(!character_player_tick(&player, 699));
    assert(character_player_tick(&player, 1));
    assert(player.frame == 2);
    character_player_placement(&player, &x, &y);
    assert(x == 90 && y == 66);
    assert(character_player_tick(&player, 900));
    assert(player.frame == 0);

    player.noninterrupt_mask = 1u << CHARACTER_ACTION_IDLE;
    character_player_notify(&player, CHARACTER_EVENT_ENTER);
    assert(player.shown == CHARACTER_ACTION_IDLE);
    player.noninterrupt_mask = 0;
    character_player_notify(&player, CHARACTER_EVENT_WEATHER_UPDATING);
    assert(player.shown == CHARACTER_ACTION_IDLE && player.frame == 0);

    pack.actions[CHARACTER_ACTION_WAVE].frames[0].png = NULL;
    character_player_init(&player, &pack);
    character_player_notify(&player, CHARACTER_EVENT_ENTER);
    assert(player.shown == CHARACTER_ACTION_IDLE);
    pack.actions[CHARACTER_ACTION_IDLE].frames[0].png = NULL;
    pack.actions[CHARACTER_ACTION_IDLE].count = 0;
    character_player_reject_shown(&player);
    assert(player.shown == CHARACTER_ACTION_ARMSDOWN || player.shown == CHARACTER_ACTION_SILHOUETTE);

    free(decoded);
    free(json);
    for (int i = 0; i < 6; ++i) free(files[i]);
}

static void test_triggers_and_layout(void)
{
    home_trigger_t trigger;
    home_trigger_reset(&trigger, false, 1000);
    home_trigger_input_t in = {.profile_empty = false, .wifi_connected = true};
    home_trigger_output_t out = home_trigger_step(&trigger, &in, 1000);
    assert(out.notify && out.event == CHARACTER_EVENT_ENTER && out.animate && !out.show_silhouette);
    out = home_trigger_step(&trigger, &in, 1000 + HOME_GREET_MS - 1);
    assert(!out.notify && out.animate);
    in.weather_fetching = true;
    out = home_trigger_step(&trigger, &in, 1000 + HOME_GREET_MS - 1);
    assert(!out.notify);
    out = home_trigger_step(&trigger, &in, 1000 + HOME_GREET_MS);
    assert(out.notify && out.event == CHARACTER_EVENT_WEATHER_UPDATING);
    in.weather_fetching = false;
    in.wifi_connected = false;
    out = home_trigger_step(&trigger, &in, 5000);
    assert(out.notify && out.event == CHARACTER_EVENT_NO_NETWORK);
    in.wifi_connected = true;
    in.weather_offline = true;
    out = home_trigger_step(&trigger, &in, 6000);
    assert(out.notify && out.event == CHARACTER_EVENT_OFFLINE);
    in.weather_offline = false;
    out = home_trigger_step(&trigger, &in, 7000);
    assert(out.notify && out.event == CHARACTER_EVENT_IDLE);
    out = home_trigger_step(&trigger, &in, 8000);
    assert(!out.notify);
    in.profile_empty = true;
    out = home_trigger_step(&trigger, &in, 9000);
    assert(out.show_silhouette && !out.animate && !out.notify);
    in.profile_empty = false;
    out = home_trigger_step(&trigger, &in, 9000);
    assert(out.notify && out.event == CHARACTER_EVENT_ENTER && !out.show_silhouette);

    int cx, cy, dx, dy;
    home_clock_group_place(100, 35, 120, 20, &cx, &cy, &dx, &dy);
    assert(cx == 4 && cy == 25 && dx == 116 && dy == 33);
    assert(home_text_top_for_baseline(HOME_NICK_BASELINE, 20, 5) == 199);
    assert(home_weather_icon_x(HOME_WEATHER_X, 48) == 82);
    assert(home_weather_phrase_x(HOME_WEATHER_X, 48, 22) == 108);
    assert(HOME_CITY_BASELINE == 244 && HOME_TEMP_BASELINE == 274 && HOME_WIND_BASELINE == 300);
}

int main(void)
{
    test_catalog();
    test_pack_and_player("main/apps/home/character/q-portrait-v1");
    test_triggers_and_layout();
    puts("character home: catalog, pack.json, shared armsdown, placement, png alpha, greet/idle, empty silhouette: PASS");
    return 0;
}
