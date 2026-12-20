#include <string.h>

#include "systems/inbox/sources/telegram_in/src/telegram_in_internal.h"

bool telegram_in_reader_open(telegram_in_reader *reader, core_str_t body) {
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = TELEGRAM_IN_JSON_DEPTH;
    limits.skip_overlong = true;
    if (reader == NULL || (body.len > 0 && body.ptr == NULL)) return false;
    if (!jpull_init(&reader->pull, reader->text, sizeof reader->text, &limits)) return false;
    return jpull_feed(&reader->pull, body, true);
}

jpull_kind_t telegram_in_next_tok(telegram_in_reader *reader) {
    jpull_kind_t kind = jpull_next(&reader->pull, &reader->tok);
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

bool telegram_in_skip_value(telegram_in_reader *reader, jpull_kind_t first) {
    size_t depth = is_container_open(first) ? 1U : 0U;
    if (!is_value_start(first)) return false;
    while (depth > 0U) {
        jpull_kind_t kind = telegram_in_next_tok(reader);
        if (kind == JP_ERROR || kind == JP_END) return false;
        if (is_container_open(kind)) depth += 1U;
        if (is_container_close(kind)) depth -= 1U;
    }
    return true;
}

static bool parse_unsigned_digits(core_str_t text, uint64_t most, uint64_t *out_value) {
    uint64_t acc = 0;
    if (text.len == 0 || text.ptr == NULL) return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (byte < '0' || byte > '9') return false;
        uint64_t digit = (uint64_t)(byte - '0');
        if (acc > (most - digit) / 10U) return false;
        acc = acc * 10U + digit;
    }
    *out_value = acc;
    return true;
}

bool telegram_in_read_u64(const telegram_in_reader *reader, jpull_kind_t kind, uint64_t most, uint64_t *out_value) {
    if (kind != JP_NUMBER || reader->tok.overlong) return false;
    return parse_unsigned_digits(reader->tok.text, most, out_value);
}

static core_str_t strip_sign(core_str_t text, bool *is_neg) {
    *is_neg = text.ptr[0] == '-';
    if (*is_neg) {
        text.ptr += 1;
        text.len -= 1;
    }
    return text;
}

bool telegram_in_read_i64(const telegram_in_reader *reader, jpull_kind_t kind, int64_t *out_value) {
    bool is_neg = false;
    uint64_t mag = 0;
    uint64_t limit = (uint64_t)INT64_MAX;
    if (kind != JP_NUMBER || reader->tok.overlong || reader->tok.text.len == 0) return false;
    core_str_t text = strip_sign(reader->tok.text, &is_neg);
    if (is_neg) limit = (uint64_t)INT64_MAX + 1U;
    if (!parse_unsigned_digits(text, limit, &mag)) return false;
    if (!is_neg) {
        *out_value = (int64_t)mag;
        return true;
    }
    *out_value = mag == (uint64_t)INT64_MAX + 1U ? INT64_MIN : -(int64_t)mag;
    return true;
}

bool telegram_in_read_str(const telegram_in_reader *reader, jpull_kind_t kind, core_str_t *out_text) {
    if (kind != JP_STRING || reader->tok.overlong) return false;
    *out_text = reader->tok.text;
    return true;
}

static uint32_t bounded_span(size_t start, size_t end) {
    size_t span = end - start;
    uint32_t out = 0;
    if (span > (size_t)SOURCES_TEXT_BYTES_MAX) return 0U;
    memcpy(&out, &span, sizeof out);
    return out;
}

uint32_t telegram_in_raw_str_len(core_str_t body, uint64_t start_offset) {
    size_t pos;
    bool escaped = false;
    if (body.ptr == NULL || start_offset >= body.len || body.ptr[start_offset] != '"') return 0;
    pos = (size_t)start_offset + 1U;
    while (pos < body.len) {
        unsigned char byte = (unsigned char)body.ptr[pos];
        pos += 1U;
        if (escaped) escaped = false;
        else if (byte == '\\') escaped = true;
        else if (byte == '"') return bounded_span((size_t)start_offset, pos);
    }
    return 0;
}
