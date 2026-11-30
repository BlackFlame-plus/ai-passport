#include "character_pack.h"

#include <ctype.h>
#include <stdbool.h>
#include <string.h>

typedef struct {
    const char *p;
    const char *end;
} js_t;

static void skip_ws(js_t *j)
{
    while (j->p < j->end && isspace((unsigned char)*j->p)) j->p++;
}

static bool eat(js_t *j, char c)
{
    skip_ws(j);
    if (j->p < j->end && *j->p == c) {
        j->p++;
        return true;
    }
    return false;
}

static bool skip_string(js_t *j)
{
    skip_ws(j);
    if (j->p >= j->end || *j->p != '"') return false;
    j->p++;
    while (j->p < j->end && *j->p != '"') {
        if (*j->p == '\\' && j->p + 1 < j->end) j->p++;
        j->p++;
    }
    if (j->p >= j->end || *j->p != '"') return false;
    j->p++;
    return true;
}

static bool parse_string(js_t *j, char *out, size_t cap)
{
    skip_ws(j);
    if (j->p >= j->end || *j->p != '"') return false;
    j->p++;
    size_t n = 0;
    while (j->p < j->end && *j->p != '"') {
        char c = *j->p++;
        if (c == '\\' && j->p < j->end) c = *j->p++;
        if (n + 1 < cap) out[n++] = c;
    }
    if (j->p >= j->end || *j->p != '"') return false;
    j->p++;
    if (cap) out[n < cap ? n : cap - 1] = '\0';
    return true;
}

static bool parse_int(js_t *j, int *out)
{
    skip_ws(j);
    int sign = 1;
    if (j->p < j->end && *j->p == '-') {
        sign = -1;
        j->p++;
    }
    if (j->p >= j->end || !isdigit((unsigned char)*j->p)) return false;
    int value = 0;
    while (j->p < j->end && isdigit((unsigned char)*j->p)) {
        value = value * 10 + (*j->p++ - '0');
    }
    *out = value * sign;
    return true;
}

static bool skip_value(js_t *j);

static bool skip_object_or_array(js_t *j, char open, char close)
{
    if (!eat(j, open)) return false;
    skip_ws(j);
    if (eat(j, close)) return true;
    for (;;) {
        if (open == '{') {
            if (!skip_string(j) || !eat(j, ':') || !skip_value(j)) return false;
        } else if (!skip_value(j)) {
            return false;
        }
        skip_ws(j);
        if (eat(j, close)) return true;
        if (!eat(j, ',')) return false;
    }
}

static bool skip_literal(js_t *j, const char *literal)
{
    skip_ws(j);
    size_t n = strlen(literal);
    if ((size_t)(j->end - j->p) < n || memcmp(j->p, literal, n) != 0) return false;
    j->p += n;
    return true;
}

static bool skip_value(js_t *j)
{
    skip_ws(j);
    if (j->p >= j->end) return false;
    if (*j->p == '"') return skip_string(j);
    if (*j->p == '{') return skip_object_or_array(j, '{', '}');
    if (*j->p == '[') return skip_object_or_array(j, '[', ']');
    if (*j->p == 't') return skip_literal(j, "true");
    if (*j->p == 'f') return skip_literal(j, "false");
    if (*j->p == 'n') return skip_literal(j, "null");
    int ignored = 0;
    return parse_int(j, &ignored);
}

static const character_blob_t *find_blob(const character_blob_t *blobs, size_t count, const char *name)
{
    for (size_t i = 0; i < count; ++i) {
        if (blobs[i].name && strcmp(blobs[i].name, name) == 0) return &blobs[i];
    }
    return NULL;
}

static void bind_frame(character_frame_t *frame, const character_blob_t *blobs, size_t blob_count)
{
    const character_blob_t *blob = find_blob(blobs, blob_count, frame->file);
    if (!blob) return;
    if (blob->kind == CHARACTER_BLOB_RAW) {
        frame->raw = blob->data;
        frame->raw_size = blob->size;
    } else {
        frame->png = blob->data;
        frame->png_size = blob->size;
    }
}

static bool parse_frame_object(js_t *j, character_frame_t *frame)
{
    if (!eat(j, '{')) return false;
    skip_ws(j);
    if (eat(j, '}')) return true;
    for (;;) {
        char key[32];
        if (!parse_string(j, key, sizeof(key)) || !eat(j, ':')) return false;
        if (strcmp(key, "file") == 0) {
            if (!parse_string(j, frame->file, sizeof(frame->file))) return false;
        } else if (strcmp(key, "foot_x") == 0 || strcmp(key, "foot_y") == 0 ||
                   strcmp(key, "width") == 0 || strcmp(key, "height") == 0 ||
                   strcmp(key, "duration_ms") == 0) {
            int value = 0;
            if (!parse_int(j, &value)) return false;
            if (strcmp(key, "foot_x") == 0) frame->foot_x = (int16_t)value;
            else if (strcmp(key, "foot_y") == 0) frame->foot_y = (int16_t)value;
            else if (strcmp(key, "width") == 0) frame->width = (uint16_t)value;
            else if (strcmp(key, "height") == 0) frame->height = (uint16_t)value;
            else frame->duration_ms = (uint16_t)value;
        } else if (!skip_value(j)) {
            return false;
        }
        skip_ws(j);
        if (eat(j, '}')) return frame->file[0] != '\0';
        if (!eat(j, ',')) return false;
    }
}

static bool parse_action(js_t *j, character_action_frames_t *action,
                         const character_blob_t *blobs, size_t blob_count)
{
    if (!eat(j, '{')) return false;
    character_frame_t single;
    memset(&single, 0, sizeof(single));
    bool saw_frames = false;
    skip_ws(j);
    if (eat(j, '}')) return true;
    for (;;) {
        char key[32];
        if (!parse_string(j, key, sizeof(key)) || !eat(j, ':')) return false;
        if (strcmp(key, "frames") == 0) {
            if (!eat(j, '[')) return false;
            saw_frames = true;
            skip_ws(j);
            if (!eat(j, ']')) {
                for (;;) {
                    if (action->count >= CHARACTER_FRAME_MAX) return false;
                    character_frame_t *frame = &action->frames[action->count];
                    memset(frame, 0, sizeof(*frame));
                    if (!parse_frame_object(j, frame)) return false;
                    bind_frame(frame, blobs, blob_count);
                    action->count++;
                    skip_ws(j);
                    if (eat(j, ']')) break;
                    if (!eat(j, ',')) return false;
                }
            }
        } else if (strcmp(key, "file") == 0) {
            if (!parse_string(j, single.file, sizeof(single.file))) return false;
        } else if (strcmp(key, "foot_x") == 0 || strcmp(key, "foot_y") == 0 ||
                   strcmp(key, "width") == 0 || strcmp(key, "height") == 0 ||
                   strcmp(key, "duration_ms") == 0) {
            int value = 0;
            if (!parse_int(j, &value)) return false;
            if (strcmp(key, "foot_x") == 0) single.foot_x = (int16_t)value;
            else if (strcmp(key, "foot_y") == 0) single.foot_y = (int16_t)value;
            else if (strcmp(key, "width") == 0) single.width = (uint16_t)value;
            else if (strcmp(key, "height") == 0) single.height = (uint16_t)value;
            else single.duration_ms = (uint16_t)value;
        } else if (!skip_value(j)) {
            return false;
        }
        skip_ws(j);
        if (eat(j, '}')) break;
        if (!eat(j, ',')) return false;
    }
    if (!saw_frames && single.file[0]) {
        action->frames[0] = single;
        bind_frame(&action->frames[0], blobs, blob_count);
        action->count = 1;
    }
    return true;
}

int character_pack_parse(const char *json, size_t length,
                         const character_blob_t *blobs, size_t blob_count,
                         character_pack_t *out)
{
    if (!json || !out) return -1;
    memset(out, 0, sizeof(*out));
    for (int i = 0; i < CHARACTER_ACTION_COUNT; ++i) out->actions[i].id = (character_action_id_t)i;
    js_t j = {json, json + length};
    if (!eat(&j, '{')) return -1;
    skip_ws(&j);
    if (eat(&j, '}')) return -1;
    for (;;) {
        char key[32];
        if (!parse_string(&j, key, sizeof(key)) || !eat(&j, ':')) return -1;
        if (strcmp(key, "id") == 0) {
            if (!parse_string(&j, out->id, sizeof(out->id))) return -1;
        } else if (strcmp(key, "anchor") == 0) {
            if (!eat(&j, '{')) return -1;
            skip_ws(&j);
            if (!eat(&j, '}')) {
                for (;;) {
                    char axis[8];
                    int value = 0;
                    if (!parse_string(&j, axis, sizeof(axis)) || !eat(&j, ':') || !parse_int(&j, &value))
                        return -1;
                    if (strcmp(axis, "x") == 0) out->anchor_x = (int16_t)value;
                    else if (strcmp(axis, "y") == 0) out->anchor_y = (int16_t)value;
                    skip_ws(&j);
                    if (eat(&j, '}')) break;
                    if (!eat(&j, ',')) return -1;
                }
            }
        } else if (strcmp(key, "actions") == 0) {
            if (!eat(&j, '{')) return -1;
            skip_ws(&j);
            if (!eat(&j, '}')) {
                for (;;) {
                    char name[32];
                    if (!parse_string(&j, name, sizeof(name)) || !eat(&j, ':')) return -1;
                    character_action_id_t id = character_catalog_id_from_name(name);
                    if (id == CHARACTER_ACTION_NONE) {
                        if (!skip_value(&j)) return -1;
                    } else if (!parse_action(&j, &out->actions[id], blobs, blob_count)) {
                        return -1;
                    }
                    skip_ws(&j);
                    if (eat(&j, '}')) break;
                    if (!eat(&j, ',')) return -1;
                }
            }
        } else if (!skip_value(&j)) {
            return -1;
        }
        skip_ws(&j);
        if (eat(&j, '}')) return out->id[0] ? 0 : -1;
        if (!eat(&j, ',')) return -1;
    }
}

void character_placement(int anchor_x, int anchor_y, int foot_x, int foot_y, int *x, int *y)
{
    *x = anchor_x - foot_x;
    *y = anchor_y - foot_y;
}
