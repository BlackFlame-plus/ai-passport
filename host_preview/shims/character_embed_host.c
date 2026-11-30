#include "apps/home/character/character_embed.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef PASSPORT_PROJECT_ROOT
#error PASSPORT_PROJECT_ROOT must be defined
#endif

#define ASSET_DIR PASSPORT_PROJECT_ROOT "/main/apps/home/character/q-portrait-v1"

typedef struct {
    const char *file;
    character_blob_kind_t kind;
    uint8_t *data;
    size_t size;
} loaded_blob_t;

static loaded_blob_t s_blobs[6];
static uint8_t *s_pack_json;
static size_t s_pack_json_len;
static uint8_t *s_bg_jpg;
static size_t s_bg_jpg_len;
static int s_ready;

static uint8_t *load_file(const char *path, size_t *out_len)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return NULL;
    }
    long len = ftell(fp);
    if (len < 0) {
        fclose(fp);
        return NULL;
    }
    rewind(fp);
    uint8_t *buf = (uint8_t *)malloc((size_t)len + 1);
    if (!buf) {
        fclose(fp);
        return NULL;
    }
    size_t n = fread(buf, 1, (size_t)len, fp);
    fclose(fp);
    buf[n] = 0;
    if (out_len) *out_len = n;
    return buf;
}

static void ensure_loaded(void)
{
    if (s_ready) return;
    static const struct {
        const char *name;
        const char *file;
        character_blob_kind_t kind;
    } spec[] = {
        {"wave.png", "wave.rgb565a8", CHARACTER_BLOB_RAW},
        {"armsdown.png", "armsdown.rgb565a8", CHARACTER_BLOB_RAW},
        {"idle_1.png", "idle_1.rgb565a8", CHARACTER_BLOB_RAW},
        {"idle_2.png", "idle_2.rgb565a8", CHARACTER_BLOB_RAW},
        {"open.png", "open.rgb565a8", CHARACTER_BLOB_RAW},
        {"silhouette.png", "silhouette.png", CHARACTER_BLOB_PNG},
    };
    char path[512];
    for (int i = 0; i < 6; ++i) {
        snprintf(path, sizeof(path), "%s/%s", ASSET_DIR, spec[i].file);
        s_blobs[i].file = spec[i].name;
        s_blobs[i].kind = spec[i].kind;
        s_blobs[i].data = load_file(path, &s_blobs[i].size);
        if (!s_blobs[i].data) {
            fprintf(stderr, "character asset missing: %s\n", path);
        }
    }
    snprintf(path, sizeof(path), "%s/pack.json", ASSET_DIR);
    s_pack_json = load_file(path, &s_pack_json_len);
    snprintf(path, sizeof(path), "%s/bg-home-240x320-q80.jpg", ASSET_DIR);
    s_bg_jpg = load_file(path, &s_bg_jpg_len);
    s_ready = 1;
}

const character_blob_t *character_embedded_blobs(size_t *count)
{
    ensure_loaded();
    static character_blob_t out[6];
    for (int i = 0; i < 6; ++i) {
        out[i].name = s_blobs[i].file;
        out[i].kind = s_blobs[i].kind;
        out[i].data = s_blobs[i].data;
        out[i].size = s_blobs[i].size;
    }
    if (count) *count = 6;
    return out;
}

const char *character_embedded_pack_json(size_t *length)
{
    ensure_loaded();
    if (length) *length = s_pack_json_len;
    return (const char *)s_pack_json;
}

const uint8_t *character_home_background_jpg(size_t *length)
{
    ensure_loaded();
    if (length) *length = s_bg_jpg_len;
    return s_bg_jpg;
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
