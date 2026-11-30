#pragma once

#include <stddef.h>
#include <stdint.h>

#include "character_catalog.h"

#ifdef __cplusplus
extern "C" {
#endif

/* One character pack: identity, world foot anchor, and per-action sprites.
 * Pixels live in the blobs. Home places a sprite with
 * x = anchor_x - foot_x, y = anchor_y - foot_y.
 */

#define CHARACTER_PACK_ID_MAX 32
#define CHARACTER_FILE_MAX 32
#define CHARACTER_FRAME_MAX 4

typedef enum {
    CHARACTER_BLOB_PNG = 0,
    CHARACTER_BLOB_RAW /* tightly packed LVGL RGB565A8: color plane then alpha plane */
} character_blob_kind_t;

typedef struct {
    const char *name; /* pack.json file name, e.g. "armsdown.png" */
    character_blob_kind_t kind;
    const uint8_t *data;
    size_t size;
} character_blob_t;

typedef struct {
    char file[CHARACTER_FILE_MAX];
    int16_t foot_x;
    int16_t foot_y;
    uint16_t width;  /* 0 when pack.json omits it; the decoder then reports the real size */
    uint16_t height;
    uint16_t duration_ms;
    const uint8_t *png;
    size_t png_size;
    const uint8_t *raw;
    size_t raw_size;
} character_frame_t;

typedef struct {
    character_action_id_t id;
    uint8_t count;
    character_frame_t frames[CHARACTER_FRAME_MAX];
} character_action_frames_t;

typedef struct {
    char id[CHARACTER_PACK_ID_MAX];
    int16_t anchor_x;
    int16_t anchor_y;
    character_action_frames_t actions[CHARACTER_ACTION_COUNT];
} character_pack_t;

/* 0 on success. Missing blob bytes leave that frame's pointer null so the
 * player can walk the fallback chain. Unknown action names are ignored.
 */
int character_pack_parse(const char *json, size_t length,
                         const character_blob_t *blobs, size_t blob_count,
                         character_pack_t *out);

void character_placement(int anchor_x, int anchor_y, int foot_x, int foot_y, int *x, int *y);

#ifdef __cplusplus
}
#endif
