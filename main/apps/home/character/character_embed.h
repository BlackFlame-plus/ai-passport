#pragma once

#include <stddef.h>
#include <stdint.h>

#include "character_pack.h"

#ifdef __cplusplus
extern "C" {
#endif

const character_blob_t *character_embedded_blobs(size_t *count);
const char *character_embedded_pack_json(size_t *length);
const uint8_t *character_home_background_jpg(size_t *length);
/* Idle frames in pack.json omit width and height. Raw blobs need both. */
void character_embedded_fill_sizes(character_pack_t *pack);

#ifdef __cplusplus
}
#endif
