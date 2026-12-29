#include <string.h>

#include "lib/base/core/units.h"
#include "systems/inbox/sources/reviews_answer/reviews_answer.h"

bool reviews_answer_reader_open(reviews_answer_reader *reader, core_str_t body) {
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = REVIEWS_ANSWER_JSON_DEPTH;
    limits.skip_overlong = true;
    if (reader == NULL || (body.len > 0 && body.ptr == NULL)) return false;
    if (!jpull_init(&reader->pull, reader->text, sizeof reader->text, &limits)) return false;
    return jpull_feed(&reader->pull, body, true);
}

jpull_kind_t reviews_answer_next_tok(reviews_answer_reader *reader) {
    jpull_kind_t kind = jpull_next(&reader->pull, &reader->tok);
    return kind == JP_NEED_MORE ? JP_ERROR : kind;
}

static bool reviews_answer_container_open(jpull_kind_t kind) {
    return kind == JP_BEGIN_OBJ || kind == JP_BEGIN_ARR;
}

static bool reviews_answer_container_close(jpull_kind_t kind) {
    return kind == JP_END_OBJ || kind == JP_END_ARR;
}

static bool reviews_answer_value_start(jpull_kind_t kind) {
    if (kind == JP_ERROR || kind == JP_END || kind == JP_KEY) return false;
    return !reviews_answer_container_close(kind);
}

bool reviews_answer_skip_value(reviews_answer_reader *reader, jpull_kind_t first) {
    size_t depth = reviews_answer_container_open(first) ? 1U : 0U;
    if (!reviews_answer_value_start(first)) return false;
    while (depth > 0U) {
        jpull_kind_t kind = reviews_answer_next_tok(reader);
        if (kind == JP_ERROR || kind == JP_END) return false;
        if (reviews_answer_container_open(kind)) depth += 1U;
        if (reviews_answer_container_close(kind)) depth -= 1U;
    }
    return true;
}

static bool reviews_answer_parse_unsigned_digits(core_str_t text, uint64_t most, uint64_t *out_value) {
    uint64_t acc = 0;
    if (text.len == 0 || text.ptr == NULL) return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (byte < '0' || byte > '9') return false;
        uint64_t digit = (uint64_t)(byte - '0');
        if (acc > (most - digit) / CORE_DECIMAL_BASE) return false;
        acc = acc * CORE_DECIMAL_BASE + digit;
    }
    *out_value = acc;
    return true;
}

bool reviews_answer_read_u64(const reviews_answer_reader *reader, jpull_kind_t kind, uint64_t most,
                             uint64_t *out_value) {
    if (kind != JP_NUMBER || reader->tok.overlong) return false;
    return reviews_answer_parse_unsigned_digits(reader->tok.text, most, out_value);
}

bool reviews_answer_read_str(const reviews_answer_reader *reader, jpull_kind_t kind, core_str_t *out_text) {
    if (kind != JP_STRING || reader->tok.overlong) return false;
    *out_text = reader->tok.text;
    return true;
}

bool reviews_answer_key_is(const jpull_tok_t *tok, const char *name) {
    return !tok->overlong && core_str_eq(tok->text, core_str_from_cstr(name));
}

bool reviews_answer_save_key(const reviews_answer_reader *reader, char room[REVIEWS_ANSWER_KEY_ROOM], jpull_tok_t *out_key) {
    *out_key = reader->tok;
    if (reader->tok.overlong || reader->tok.text.len >= REVIEWS_ANSWER_KEY_ROOM ||
        (reader->tok.text.len > 0 && reader->tok.text.ptr == NULL)) {
        out_key->overlong = true;
        out_key->text = (core_str_t){NULL, 0};
        return true;
    }
    if (reader->tok.text.len > 0) memcpy(room, reader->tok.text.ptr, reader->tok.text.len);
    room[reader->tok.text.len] = '\0';
    out_key->text = (core_str_t){room, reader->tok.text.len};
    return true;
}

static uint32_t reviews_answer_bounded_span(size_t start, size_t end) {
    size_t span = end - start;
    uint32_t out = 0;
    if (span > (size_t)SOURCES_TEXT_BYTES_MAX) return 0U;
    memcpy(&out, &span, sizeof out);
    return out;
}

uint32_t reviews_answer_raw_str_len(core_str_t body, uint64_t start_offset) {
    size_t pos;
    bool escaped = false;
    if (body.ptr == NULL || start_offset >= body.len || body.ptr[start_offset] != '"') return 0;
    pos = (size_t)start_offset + 1U;
    while (pos < body.len) {
        unsigned char byte = (unsigned char)body.ptr[pos];
        pos += 1U;
        if (escaped) escaped = false;
        else if (byte == '\\') escaped = true;
        else if (byte == '"') return reviews_answer_bounded_span((size_t)start_offset, pos);
    }
    return 0;
}
