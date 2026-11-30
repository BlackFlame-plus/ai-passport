#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Largest default-pack frame is the silhouette at 100x95 or open at 88x138.
 * The reusable home buffer is one frame, freed when home closes.
 * 100 rather than 96 because silhouette.png is 100 px wide.
 */
#define CHARACTER_FRAME_MAX_W 100
#define CHARACTER_FRAME_MAX_H 140
#define CHARACTER_FRAME_BYTES (CHARACTER_FRAME_MAX_W * CHARACTER_FRAME_MAX_H * 3)

/* Decode an 8-bit non-interlaced RGBA PNG into LVGL RGB565A8:
 * color plane first (width*2 bytes per row, little-endian RGB565),
 * then a tightly packed A8 plane (width bytes per row).
 * Returns 0 on success.
 */
int character_png_decode(const uint8_t *png, size_t png_len,
                         uint8_t *dst, size_t dst_cap,
                         uint16_t *out_w, uint16_t *out_h);

#ifdef __cplusplus
}
#endif
