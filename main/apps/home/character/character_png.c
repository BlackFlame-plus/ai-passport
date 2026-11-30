#include "character_png.h"

#include "miniz_shim.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static uint32_t read_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static uint8_t paeth(uint8_t a, uint8_t b, uint8_t c)
{
    const int p = (int)a + (int)b - (int)c;
    const int pa = abs(p - (int)a);
    const int pb = abs(p - (int)b);
    const int pc = abs(p - (int)c);
    if (pa <= pb && pa <= pc) return a;
    if (pb <= pc) return b;
    return c;
}

static int unpack_rgba(const uint8_t *raw, uint16_t width, uint16_t height,
                       uint8_t *dst, size_t dst_cap)
{
    const size_t row_bytes = (size_t)width * 4;
    const size_t color_stride = (size_t)width * 2;
    const size_t needed = color_stride * height + (size_t)width * height;
    if (dst_cap < needed) return -2;
    uint8_t prev[CHARACTER_FRAME_MAX_W * 4];
    uint8_t cur[CHARACTER_FRAME_MAX_W * 4];
    memset(prev, 0, row_bytes);
    uint8_t *alpha = dst + color_stride * height;
    for (uint16_t y = 0; y < height; ++y) {
        const uint8_t *row = raw + (size_t)y * (row_bytes + 1);
        const uint8_t filter = row[0];
        const uint8_t *src = row + 1;
        if (filter > 4) return -5;
        for (size_t i = 0; i < row_bytes; ++i) {
            const uint8_t left = i >= 4 ? cur[i - 4] : 0;
            const uint8_t up = prev[i];
            const uint8_t up_left = i >= 4 ? prev[i - 4] : 0;
            uint8_t value = src[i];
            if (filter == 1) value = (uint8_t)(value + left);
            else if (filter == 2) value = (uint8_t)(value + up);
            else if (filter == 3) value = (uint8_t)(value + (uint8_t)((left + up) / 2));
            else if (filter == 4) value = (uint8_t)(value + paeth(left, up, up_left));
            cur[i] = value;
        }
        for (uint16_t x = 0; x < width; ++x) {
            const uint8_t r = cur[x * 4];
            const uint8_t g = cur[x * 4 + 1];
            const uint8_t b = cur[x * 4 + 2];
            const uint8_t a = cur[x * 4 + 3];
            const uint16_t rgb = (uint16_t)(((r & 0xF8u) << 8) | ((g & 0xFCu) << 3) | (b >> 3));
            dst[color_stride * y + (size_t)x * 2] = (uint8_t)(rgb & 0xFFu);
            dst[color_stride * y + (size_t)x * 2 + 1] = (uint8_t)(rgb >> 8);
            alpha[(size_t)width * y + x] = a;
        }
        memcpy(prev, cur, row_bytes);
    }
    return 0;
}

int character_png_decode(const uint8_t *png, size_t png_len,
                         uint8_t *dst, size_t dst_cap,
                         uint16_t *out_w, uint16_t *out_h)
{
    static const uint8_t kSig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    if (!png || !dst || !out_w || !out_h || png_len < 8 || memcmp(png, kSig, 8) != 0) return -1;
    uint32_t width = 0, height = 0;
    bool saw_header = false;
    size_t idat_cap = 0, idat_len = 0;
    uint8_t *idat = NULL;
    size_t offset = 8;
    while (offset + 12 <= png_len) {
        const uint32_t length = read_be32(png + offset);
        const uint8_t *type = png + offset + 4;
        if (offset + 12u + length > png_len) {
            free(idat);
            return -1;
        }
        const uint8_t *data = png + offset + 8;
        if (memcmp(type, "IHDR", 4) == 0) {
            if (length < 13) {
                free(idat);
                return -1;
            }
            width = read_be32(data);
            height = read_be32(data + 4);
            const uint8_t bit = data[8], color = data[9], interlace = data[12];
            if (bit != 8 || color != 6 || data[10] != 0 || data[11] != 0 || interlace != 0 ||
                width == 0 || height == 0 || width > CHARACTER_FRAME_MAX_W ||
                height > CHARACTER_FRAME_MAX_H) {
                free(idat);
                return -2;
            }
            saw_header = true;
        } else if (memcmp(type, "IDAT", 4) == 0) {
            if (idat_len + length > 64 * 1024) {
                free(idat);
                return -2;
            }
            if (idat_len + length > idat_cap) {
                size_t cap = idat_cap ? idat_cap * 2 : 4096;
                while (cap < idat_len + length) cap *= 2;
                uint8_t *grown = realloc(idat, cap);
                if (!grown) {
                    free(idat);
                    return -3;
                }
                idat = grown;
                idat_cap = cap;
            }
            memcpy(idat + idat_len, data, length);
            idat_len += length;
        } else if (memcmp(type, "IEND", 4) == 0) {
            break;
        }
        offset += 12u + length;
    }
    if (!saw_header || !idat) {
        free(idat);
        return -1;
    }
    const size_t raw_size = ((size_t)width * 4u + 1u) * height;
    uint8_t *raw = malloc(raw_size);
    tinfl_decompressor *decomp = tinfl_decompressor_alloc();
    if (!raw || !decomp) {
        free(raw);
        tinfl_decompressor_free(decomp);
        free(idat);
        return -3;
    }
    tinfl_init(decomp);
    size_t in_size = idat_len;
    size_t out_size = raw_size;
    const tinfl_status status = tinfl_decompress(
        decomp, idat, &in_size, raw, raw, &out_size,
        TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    tinfl_decompressor_free(decomp);
    free(idat);
    int result = -4;
    if (status == TINFL_STATUS_DONE && out_size == raw_size)
        result = unpack_rgba(raw, (uint16_t)width, (uint16_t)height, dst, dst_cap);
    free(raw);
    if (result == 0) {
        *out_w = (uint16_t)width;
        *out_h = (uint16_t)height;
    }
    return result;
}
