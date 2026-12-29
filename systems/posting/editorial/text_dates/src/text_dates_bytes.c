#include "systems/posting/editorial/text_dates/src/text_dates_internal.h"

#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"

enum {
    TEXT_DATES_LEAD_PAYLOAD = 0x7F,
    TEXT_DATES_CASE_STEP = 0x20,
    TEXT_DATES_CYRILLIC_LEAD_FIRST = 0xD0,
    TEXT_DATES_CYRILLIC_LEAD_LAST = 0xD1,
    TEXT_DATES_CYRILLIC_CAPITAL_FIRST = 0x0410,
    TEXT_DATES_CYRILLIC_CAPITAL_LAST = 0x042F,
    TEXT_DATES_CYRILLIC_CAPITAL_IO = 0x0401,
    TEXT_DATES_CYRILLIC_SMALL_IO = 0x0451,
    TEXT_DATES_CAPITAL_A_UMLAUT = 0x00C4,
    TEXT_DATES_ACCENTED_LATIN_FIRST = 0x00C0,
    TEXT_DATES_ACCENTED_LATIN_LAST = 0x024F,
    TEXT_DATES_MULTIPLICATION_SIGN = 0x00D7,
    TEXT_DATES_DIVISION_SIGN = 0x00F7,
    TEXT_DATES_GREEK_FIRST = 0x0370,
    TEXT_DATES_CYRILLIC_LAST = 0x052F,
    TEXT_DATES_DASH_FIRST = 0x2010,
    TEXT_DATES_DASH_LAST = 0x2015,
    TEXT_DATES_MINUS_SIGN = 0x2212
};

enum {
    TEXT_DATES_LONG_DASH_LEAD = 0xE2,
    TEXT_DATES_LONG_DASH_SECOND = 0x80,
    TEXT_DATES_EN_DASH_END = 0x93,
    TEXT_DATES_EM_DASH_END = 0x94,
    TEXT_DATES_LONG_DASH_BYTES = 3
};

uint8_t text_dates_byte(text_dates_ctx *ctx, size_t pos) {
    uint8_t byte = 0;
    if (pos >= ctx->text.len) {
        return 0;
    }
    memcpy(&byte, ctx->text.ptr + pos, 1u);
    ctx->out->looks += 1u;
    return byte;
}

uint8_t text_dates_u8(uint32_t value) {
    uint8_t byte = 0;
    if (value > UINT8_MAX) {
        return 0;
    }
    memcpy(&byte, &value, 1u);
    return byte;
}

bool text_dates_is_digit(uint8_t byte) {
    return byte >= '0' && byte <= '9';
}

bool text_dates_is_ascii_alpha(uint8_t byte) {
    return (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z');
}

bool text_dates_point_is_digit(uint32_t point) {
    return point >= (uint32_t)'0' && point <= (uint32_t)'9';
}

bool text_dates_is_cyrillic_lead(uint8_t byte) {
    return byte == TEXT_DATES_CYRILLIC_LEAD_FIRST || byte == TEXT_DATES_CYRILLIC_LEAD_LAST;
}

bool text_dates_can_start_month(uint8_t byte) {
    return text_dates_is_ascii_alpha(byte) || text_dates_is_cyrillic_lead(byte);
}

size_t text_dates_skip_space(text_dates_ctx *ctx, size_t pos) {
    while (pos < ctx->text.len) {
        uint8_t byte = text_dates_byte(ctx, pos);
        if (byte != ' ' && byte != '\t') {
            break;
        }
        pos += 1u;
    }
    return pos;
}

bool text_dates_decode_raw(core_str_t text, size_t pos, uint32_t *point, size_t *width) {
    if (pos >= text.len) return false;
    const unsigned char *bytes = (const unsigned char *)text.ptr + pos;
    if (bytes[0] < UTF8_ONE_BYTE_LIMIT) {
        *point = bytes[0];
        *width = 1u;
        return true;
    }
    const size_t length = json_utf8_seq_len(bytes, text.len - pos);
    if (length == 0u) return false;
    uint32_t value = bytes[0] & ((uint32_t)TEXT_DATES_LEAD_PAYLOAD >> length);
    for (size_t idx = 1u; idx < length; idx++) {
        value = (value << UTF8_CONTINUATION_BITS) | (bytes[idx] & (uint32_t)UTF8_CONTINUATION_MASK);
    }
    *point = value;
    *width = length;
    return true;
}

bool text_dates_decode(text_dates_ctx *ctx, size_t pos, uint32_t *point, size_t *width) {
    bool valid = text_dates_decode_raw(ctx->text, pos, point, width);
    if (!valid) {
        *point = 0;
        *width = 1u;
        ctx->out->looks += 1u;
        return false;
    }
    ctx->out->looks += (uint64_t)*width;
    return true;
}

uint32_t text_dates_fold_point(uint32_t point) {
    if (point >= 'A' && point <= 'Z') return point + TEXT_DATES_CASE_STEP;
    if (point >= TEXT_DATES_CYRILLIC_CAPITAL_FIRST && point <= TEXT_DATES_CYRILLIC_CAPITAL_LAST) return point + TEXT_DATES_CASE_STEP;
    if (point == TEXT_DATES_CYRILLIC_CAPITAL_IO) return TEXT_DATES_CYRILLIC_SMALL_IO;
    return point == TEXT_DATES_CAPITAL_A_UMLAUT ? point + TEXT_DATES_CASE_STEP : point;
}

bool text_dates_is_letter_point(uint32_t point) {
    if ((point >= 'A' && point <= 'Z') || (point >= 'a' && point <= 'z')) {
        return true;
    }
    if (point >= TEXT_DATES_ACCENTED_LATIN_FIRST && point <= TEXT_DATES_ACCENTED_LATIN_LAST) {
        return point != TEXT_DATES_MULTIPLICATION_SIGN && point != TEXT_DATES_DIVISION_SIGN;
    }
    return point >= TEXT_DATES_GREEK_FIRST && point <= TEXT_DATES_CYRILLIC_LAST;
}

static bool text_dates_is_word_point(uint32_t point) {
    return text_dates_is_letter_point(point) || text_dates_point_is_digit(point);
}

bool text_dates_is_currency_point(uint32_t point) {
    static const uint32_t signs[] = {
        0x0024u, 0x00A2u, 0x00A3u, 0x00A4u, 0x00A5u, 0x09F2u, 0x09F3u, 0x0E3Fu,
        0x17DBu, 0x20A0u, 0x20A1u, 0x20A2u, 0x20A3u, 0x20A4u, 0x20A5u, 0x20A6u,
        0x20A7u, 0x20A8u, 0x20A9u, 0x20AAu, 0x20ABu, 0x20ACu, 0x20ADu, 0x20AEu,
        0x20AFu, 0x20B0u, 0x20B1u, 0x20B2u, 0x20B3u, 0x20B4u, 0x20B5u, 0x20B6u,
        0x20B7u, 0x20B8u, 0x20B9u, 0x20BAu, 0x20BBu, 0x20BCu, 0x20BDu, 0x20BEu,
        0x20BFu, 0x20C0u
    };
    for (size_t idx = 0u; idx < sizeof signs / sizeof signs[0]; idx++) {
        if (signs[idx] == point) {
            return true;
        }
    }
    return false;
}

static bool text_dates_prev_point(core_str_t text, size_t pos, uint32_t *point, size_t *width) {
    for (size_t back = 1u; back <= UTF8_MAX_LENGTH && back <= pos; back++) {
        if (text_dates_decode_raw(text, pos - back, point, width) && *width == back) return true;
    }
    *width = 1u;
    return false;
}

static bool text_dates_left_punct(uint32_t point) {
    if (point >= TEXT_DATES_DASH_FIRST && point <= TEXT_DATES_DASH_LAST) return true;
    if (point == TEXT_DATES_MINUS_SIGN) return true;
    return point == '.' || point == '/' || point == ':' || point == '-' || point == '+';
}

size_t text_dates_joint(text_dates_ctx *ctx, size_t pos) {
    uint8_t byte = text_dates_byte(ctx, pos);
    if (byte == '-' || byte == '/') return pos + 1u;
    if (byte != TEXT_DATES_LONG_DASH_LEAD || text_dates_byte(ctx, pos + 1u) != TEXT_DATES_LONG_DASH_SECOND) return 0u;
    const size_t end = pos + TEXT_DATES_LONG_DASH_BYTES;
    const uint8_t last = text_dates_byte(ctx, end - 1u);
    return last == TEXT_DATES_EN_DASH_END || last == TEXT_DATES_EM_DASH_END ? end : 0u;
}

bool text_dates_left_ok(text_dates_ctx *ctx, size_t pos) {
    if (pos == 0u || pos == ctx->joined_at) return true;
    uint32_t point = 0u;
    size_t width = 0u;
    bool valid = text_dates_prev_point(ctx->text, pos, &point, &width);
    ctx->out->looks += (uint64_t)width;
    return !valid || !(text_dates_is_word_point(point) || text_dates_is_currency_point(point) || text_dates_left_punct(point));
}

bool text_dates_right_ok(text_dates_ctx *ctx, size_t pos) {
    if (pos >= ctx->text.len) {
        return true;
    }
    uint32_t point = 0u;
    size_t width = 0u;
    if (!text_dates_decode_raw(ctx->text, pos, &point, &width)) return true;
    ctx->out->looks += (uint64_t)width;
    if (point == ':') return !text_dates_is_digit(text_dates_byte(ctx, pos + 1u));
    if (point == '/') return text_dates_date_follows(ctx, pos + 1u);
    return !text_dates_is_word_point(point);
}

bool text_dates_year_right_ok(text_dates_ctx *ctx, size_t pos) {
    uint32_t point = 0u;
    size_t width = 0u;
    if (!text_dates_decode(ctx, pos, &point, &width)) return text_dates_right_ok(ctx, pos);
    if (text_dates_fold_point(point) == TEXT_DATES_YEAR_LETTER) return text_dates_right_ok(ctx, pos + width);
    return text_dates_right_ok(ctx, pos);
}

bool text_dates_match_prefix(text_dates_ctx *ctx, size_t pos, core_str_t word, size_t *end) {
    size_t cursor = pos;
    size_t word_pos = 0u;
    while (word_pos < word.len) {
        uint32_t text_point = 0u;
        uint32_t word_point = 0u;
        size_t text_width = 0u;
        size_t word_width = 0u;
        if (!text_dates_decode(ctx, cursor, &text_point, &text_width)) return false;
        if (!text_dates_decode_raw(word, word_pos, &word_point, &word_width)) return false;
        if (text_dates_fold_point(text_point) != word_point) return false;
        cursor += text_width;
        word_pos += word_width;
    }
    *end = cursor;
    return true;
}

static bool text_dates_after_word_ok(text_dates_ctx *ctx, size_t pos) {
    if (pos >= ctx->text.len) {
        return true;
    }
    uint32_t point = 0u;
    size_t width = 0u;
    return !text_dates_decode(ctx, pos, &point, &width) || !text_dates_is_word_point(point);
}

bool text_dates_match_word(text_dates_ctx *ctx, size_t pos, const char *word, size_t *end) {
    size_t word_len = strlen(word);
    core_str_t word_text = {.ptr = word, .len = word_len};
    size_t cursor = 0u;
    if (!text_dates_match_prefix(ctx, pos, word_text, &cursor)) {
        return false;
    }
    if (!text_dates_after_word_ok(ctx, cursor)) {
        return false;
    }
    *end = cursor;
    return true;
}

static uint8_t text_dates_ascii_lower(uint8_t byte) {
    static const uint8_t lower[26] = "abcdefghijklmnopqrstuvwxyz";
    if (byte >= 'A' && byte <= 'Z') {
        return lower[byte - 'A'];
    }
    return byte;
}

static bool text_dates_ascii_ci_prefix(text_dates_ctx *ctx, size_t pos, const char *word) {
    size_t word_len = strlen(word);
    if (pos > ctx->text.len || word_len > ctx->text.len - pos) {
        return false;
    }
    for (size_t idx = 0u; idx < word_len; idx++) {
        uint8_t byte = text_dates_byte(ctx, pos + idx);
        if (text_dates_ascii_lower(byte) != (uint8_t)word[idx]) {
            return false;
        }
    }
    return true;
}

static bool text_dates_link_starts(text_dates_ctx *ctx, size_t pos, uint8_t first) {
    uint8_t lower = text_dates_ascii_lower(first);
    if (lower == 'h') return text_dates_ascii_ci_prefix(ctx, pos, "http");
    if (lower == 'w') return text_dates_ascii_ci_prefix(ctx, pos, "www.");
    if (lower == 't') return text_dates_ascii_ci_prefix(ctx, pos, "t.me/");
    return false;
}

static size_t text_dates_link_span(text_dates_ctx *ctx, size_t pos) {
    size_t end = pos;
    while (end < ctx->text.len) {
        uint8_t byte = text_dates_byte(ctx, end);
        if (byte <= ' ') break;
        end += 1u;
    }
    return end;
}

size_t text_dates_link_end(text_dates_ctx *ctx, size_t pos, uint8_t first) {
    if (!text_dates_link_starts(ctx, pos, first)) return 0u;
    return text_dates_link_span(ctx, pos);
}
