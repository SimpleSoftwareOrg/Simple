#include <string.h>

#include "systems/inbox/sources/hooks_in/src/hooks_in_internal.h"

bool hooks_in_reader_open(hooks_in_reader *reader, core_str_t body) {
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = HOOKS_IN_JSON_DEPTH;
    limits.skip_overlong = true;
    if (reader == NULL || (body.len > 0 && body.ptr == NULL)) return false;
    reader->tokens = 0;
    reader->reserved = 0;
    if (!jpull_init(&reader->pull, reader->text, sizeof reader->text, &limits)) return false;
    return jpull_feed(&reader->pull, body, true);
}

jpull_kind_t hooks_in_next_tok(hooks_in_reader *reader) {
    jpull_kind_t kind;
    if (reader == NULL || reader->tokens >= HOOKS_IN_JSON_TOKENS_MAX) return JP_ERROR;
    reader->tokens += 1U;
    kind = jpull_next(&reader->pull, &reader->tok);
    return kind == JP_NEED_MORE ? JP_ERROR : kind;
}

static bool is_container_open(jpull_kind_t kind) {
    return kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR;
}

static bool is_container_close(jpull_kind_t kind) {
    return kind == JP_END_OBJ || kind == JP_END_ARR;
}

static bool is_value_start(jpull_kind_t kind) {
    if (kind == JP_ERROR || kind == JP_END || kind == JP_KEY) return false;
    return !is_container_close(kind);
}

bool hooks_in_skip_value(hooks_in_reader *reader, jpull_kind_t first) {
    size_t depth = is_container_open(first) ? 1U : 0U;
    if (!is_value_start(first)) return false;
    while (depth > 0U) {
        jpull_kind_t kind = hooks_in_next_tok(reader);
        if (kind == JP_ERROR || kind == JP_END) return false;
        if (is_container_open(kind)) depth += 1U;
        if (is_container_close(kind)) depth -= 1U;
    }
    return true;
}

bool hooks_in_key_is(const jpull_tok_t *tok, const char *name) {
    return tok != NULL && !tok->overlong && core_str_eq(tok->text, core_str_from_cstr(name));
}

bool hooks_in_save_key(const hooks_in_reader *reader, char room[HOOKS_IN_KEY_MAX_BYTES], jpull_tok_t *out_key) {
    *out_key = reader->tok;
    if (reader->tok.overlong || reader->tok.text.len >= HOOKS_IN_KEY_MAX_BYTES) {
        out_key->overlong = true;
        out_key->text = (core_str_t){NULL, 0};
        return true;
    }
    memcpy(room, reader->tok.text.ptr, reader->tok.text.len);
    room[reader->tok.text.len] = '\0';
    out_key->text = (core_str_t){room, reader->tok.text.len};
    return true;
}

bool hooks_in_read_str(const hooks_in_reader *reader, jpull_kind_t kind, core_str_t *out_text) {
    if (kind != JP_STRING || reader->tok.overlong) return false;
    *out_text = reader->tok.text;
    return true;
}

bool hooks_in_read_id(const hooks_in_reader *reader, jpull_kind_t kind, char room[HOOKS_IN_ID_MAX_BYTES],
                      uint32_t *out_len) {
    core_str_t text;
    if (!hooks_in_read_str(reader, kind, &text)) return false;
    if (text.len == 0 || text.len > HOOKS_IN_ID_MAX_BYTES || text.ptr == NULL) return false;
    memcpy(room, text.ptr, text.len);
    return hooks_in_size_to_u32(text.len, HOOKS_IN_ID_MAX_BYTES, out_len);
}

bool hooks_in_read_u63(const hooks_in_reader *reader, jpull_kind_t kind, int64_t *out_value) {
    uint64_t acc = 0;
    uint64_t limit = (uint64_t)INT64_MAX;
    core_str_t text;
    if (kind != JP_NUMBER || reader->tok.overlong) return false;
    text = reader->tok.text;
    if (text.len == 0 || text.ptr == NULL) return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        uint64_t digit;
        if (byte < '0' || byte > '9') return false;
        digit = (uint64_t)(byte - '0');
        if (acc > (limit - digit) / 10U) return false;
        acc = acc * 10U + digit;
    }
    *out_value = (int64_t)acc;
    return true;
}

static bool find_closing_quote(core_str_t body, size_t content_start, size_t *out_end) {
    bool escaped = false;
    for (size_t cursor = content_start; cursor < body.len; cursor++) {
        unsigned char byte = (unsigned char)body.ptr[cursor];
        if (escaped) escaped = false;
        else if (byte == '\\') escaped = true;
        else if (byte == '"') {
            *out_end = cursor;
            return true;
        }
    }
    return false;
}

bool hooks_in_raw_content_span(core_str_t body, uint64_t quote_offset, uint32_t *out_offset, uint32_t *out_len) {
    size_t content_start;
    size_t end_quote = 0;
    if (body.ptr == NULL || out_offset == NULL || out_len == NULL) return false;
    if (quote_offset >= body.len || body.ptr[quote_offset] != '"') return false;
    content_start = (size_t)quote_offset + 1U;
    if (!find_closing_quote(body, content_start, &end_quote)) return false;
    return hooks_in_size_to_u32(content_start, SOURCES_TEXT_BYTES_MAX, out_offset) &&
           hooks_in_size_to_u32(end_quote - content_start, SOURCES_TEXT_BYTES_MAX, out_len);
}
