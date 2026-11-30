#include "character_embed.h"

#include <string.h>

/* RGB565A8 frames are generated from the pack PNGs. armsdown is stored once
 * and reused as idle frame 0. Silhouette stays PNG and is decoded only for an
 * empty profile.
 */
extern const uint8_t pack_json_start[] asm("_binary_pack_json_start");
extern const uint8_t pack_json_end[] asm("_binary_pack_json_end");
extern const uint8_t wave_rgb565a8_start[] asm("_binary_wave_rgb565a8_start");
extern const uint8_t wave_rgb565a8_end[] asm("_binary_wave_rgb565a8_end");
extern const uint8_t armsdown_rgb565a8_start[] asm("_binary_armsdown_rgb565a8_start");
extern const uint8_t armsdown_rgb565a8_end[] asm("_binary_armsdown_rgb565a8_end");
extern const uint8_t idle_1_rgb565a8_start[] asm("_binary_idle_1_rgb565a8_start");
extern const uint8_t idle_1_rgb565a8_end[] asm("_binary_idle_1_rgb565a8_end");
extern const uint8_t idle_2_rgb565a8_start[] asm("_binary_idle_2_rgb565a8_start");
extern const uint8_t idle_2_rgb565a8_end[] asm("_binary_idle_2_rgb565a8_end");
extern const uint8_t open_rgb565a8_start[] asm("_binary_open_rgb565a8_start");
extern const uint8_t open_rgb565a8_end[] asm("_binary_open_rgb565a8_end");
extern const uint8_t silhouette_png_start[] asm("_binary_silhouette_png_start");
extern const uint8_t silhouette_png_end[] asm("_binary_silhouette_png_end");
extern const uint8_t bg_home_240x320_q80_jpg_start[] asm("_binary_bg_home_240x320_q80_jpg_start");
extern const uint8_t bg_home_240x320_q80_jpg_end[] asm("_binary_bg_home_240x320_q80_jpg_end");

static size_t embed_size(const uint8_t *start, const uint8_t *end)
{
    return (size_t)(end - start);
}

const character_blob_t *character_embedded_blobs(size_t *count)
{
    static character_blob_t blobs[6];
    static int ready = 0;
    if (!ready) {
        const character_blob_t spec[] = {
            {"wave.png", CHARACTER_BLOB_RAW, wave_rgb565a8_start, 0},
            {"armsdown.png", CHARACTER_BLOB_RAW, armsdown_rgb565a8_start, 0},
            {"idle_1.png", CHARACTER_BLOB_RAW, idle_1_rgb565a8_start, 0},
            {"idle_2.png", CHARACTER_BLOB_RAW, idle_2_rgb565a8_start, 0},
            {"open.png", CHARACTER_BLOB_RAW, open_rgb565a8_start, 0},
            {"silhouette.png", CHARACTER_BLOB_PNG, silhouette_png_start, 0},
        };
        const uint8_t *ends[] = {
            wave_rgb565a8_end, armsdown_rgb565a8_end, idle_1_rgb565a8_end,
            idle_2_rgb565a8_end, open_rgb565a8_end, silhouette_png_end,
        };
        for (int i = 0; i < 6; ++i) {
            blobs[i] = spec[i];
            blobs[i].size = embed_size(spec[i].data, ends[i]);
        }
        ready = 1;
    }
    if (count) *count = 6;
    return blobs;
}

const char *character_embedded_pack_json(size_t *length)
{
    if (length) *length = embed_size(pack_json_start, pack_json_end);
    return (const char *)pack_json_start;
}

const uint8_t *character_home_background_jpg(size_t *length)
{
    if (length) *length = embed_size(bg_home_240x320_q80_jpg_start, bg_home_240x320_q80_jpg_end);
    return bg_home_240x320_q80_jpg_start;
}

void character_embedded_fill_sizes(character_pack_t *pack)
{
    static const struct {
        const char *file;
        uint16_t width;
        uint16_t height;
    } sizes[] = {
        {"wave.png", 66, 138},
        {"armsdown.png", 58, 138},
        {"idle_1.png", 59, 138},
        {"idle_2.png", 59, 138},
        {"open.png", 88, 138},
        {"silhouette.png", 100, 95},
    };
    if (!pack) return;
    for (int action = 0; action < CHARACTER_ACTION_COUNT; ++action) {
        for (uint8_t frame = 0; frame < pack->actions[action].count; ++frame) {
            character_frame_t *item = &pack->actions[action].frames[frame];
            if (item->width && item->height) continue;
            for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); ++i) {
                if (strcmp(item->file, sizes[i].file) == 0) {
                    item->width = sizes[i].width;
                    item->height = sizes[i].height;
                }
            }
        }
    }
}
