#include <string.h>

#include "systems/outside/icash/icash_lines/src/icash_lines_part.h"

bool icash_lines_reader_open(lines_reader *reader, const unsigned char *body, uint32_t bytes) {
    jpull_limits_t limits = jpull_limits_default();
    core_str_t chunk;
    limits.max_depth = LINES_JSON_DEPTH;
    limits.skip_overlong = true;
    memset(&reader->token, 0, sizeof reader->token);
    if (!jpull_init(&reader->pull, reader->strings, sizeof reader->strings, &limits)) return false;
    chunk.ptr = (const char *)body;
    chunk.len = bytes;
    if (bytes == 0) chunk.ptr = NULL;
    return jpull_feed(&reader->pull, chunk, true);
}

jpull_kind_t icash_lines_reader_next(lines_reader *reader) {
    jpull_kind_t kind = jpull_next(&reader->pull, &reader->token);
    return kind == JP_NEED_MORE ? JP_ERROR : kind;
}

static bool opens(jpull_kind_t kind) {
    return kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR;
}

static bool closes(jpull_kind_t kind) {
    return kind == JP_END_OBJ || kind == JP_END_ARR;
}

static bool starts_a_value(jpull_kind_t kind) {
    return kind != JP_ERROR && kind != JP_END && kind != JP_KEY && !closes(kind);
}

bool icash_lines_reader_skip(lines_reader *reader, jpull_kind_t first) {
    uint32_t depth = opens(first) ? 1u : 0u;
    if (!starts_a_value(first)) return false;
    while (depth > 0) {
        jpull_kind_t kind = icash_lines_reader_next(reader);
        if (kind == JP_ERROR || kind == JP_END) return false;
        if (opens(kind)) depth++;
        if (closes(kind)) depth--;
    }
    return true;
}

uint8_t icash_lines_key_index(const lines_reader *reader, const char *const *keys, uint8_t count) {
    if (reader->token.overlong) return count;
    for (uint8_t index = 0; index < count; index++) {
        if (icash_lines_text_is(reader->token.text, keys[index])) return index;
    }
    return count;
}

bool icash_lines_scalar(const lines_reader *reader, jpull_kind_t kind, core_str_t *text) {
    if ((kind != JP_NUMBER && kind != JP_STRING) || reader->token.overlong) return false;
    *text = reader->token.text;
    return true;
}

bool icash_lines_string(const lines_reader *reader, jpull_kind_t kind, core_str_t *text) {
    if (kind != JP_STRING || reader->token.overlong) return false;
    *text = reader->token.text;
    return true;
}

bool icash_lines_take_key(uint32_t *seen, uint8_t key) {
    uint32_t bit = 1u << key;
    bool fresh = (*seen & bit) == 0;
    *seen |= bit;
    return fresh;
}
