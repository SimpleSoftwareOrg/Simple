#include "systems/posting/editorial/text_dates/src/text_dates_internal.h"

#include <string.h>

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
    if (value > 0xFFu) {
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

bool text_dates_point_is_ascii_alpha(uint32_t point) {
    return (point >= (uint32_t)'A' && point <= (uint32_t)'Z') ||
           (point >= (uint32_t)'a' && point <= (uint32_t)'z');
}

bool text_dates_can_start_month(uint8_t byte) {
    return text_dates_is_ascii_alpha(byte) || byte == 0xD0u || byte == 0xD1u;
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

static uint8_t text_dates_raw_byte(core_str_t text, size_t pos) {
    uint8_t byte = 0;
    if (pos < text.len) {
        memcpy(&byte, text.ptr + pos, 1u);
    }
    return byte;
}

static bool text_dates_cont(uint8_t byte) {
    return (byte & 0xC0u) == 0x80u;
}

static bool text_dates_decode_two(core_str_t text, size_t pos, uint32_t *point, size_t *width) {
    if (text.len - pos < 2u) {
        return false;
    }
    uint8_t first = text_dates_raw_byte(text, pos);
    uint8_t second = text_dates_raw_byte(text, pos + 1u);
    if (!text_dates_cont(second)) {
        return false;
    }
    *point = ((uint32_t)(first & 0x1Fu) << 6) | (uint32_t)(second & 0x3Fu);
    *width = 2u;
    return true;
}

static bool text_dates_decode_three(core_str_t text, size_t pos, uint32_t *point, size_t *width) {
    if (text.len - pos < 3u) {
        return false;
    }
    uint8_t first = text_dates_raw_byte(text, pos);
    uint8_t second = text_dates_raw_byte(text, pos + 1u);
    uint8_t third = text_dates_raw_byte(text, pos + 2u);
    if (!text_dates_cont(second) || !text_dates_cont(third)) {
        return false;
    }
    if ((first == 0xE0u && second < 0xA0u) || (first == 0xEDu && second > 0x9Fu)) {
        return false;
    }
    *point = ((uint32_t)(first & 0x0Fu) << 12) | ((uint32_t)(second & 0x3Fu) << 6) |
             (uint32_t)(third & 0x3Fu);
    *width = 3u;
    return true;
}

static bool text_dates_decode_four(core_str_t text, size_t pos, uint32_t *point, size_t *width) {
    if (text.len - pos < 4u) {
        return false;
    }
    uint8_t first = text_dates_raw_byte(text, pos);
    uint8_t second = text_dates_raw_byte(text, pos + 1u);
    uint8_t third = text_dates_raw_byte(text, pos + 2u);
    uint8_t fourth = text_dates_raw_byte(text, pos + 3u);
    if (!text_dates_cont(second) || !text_dates_cont(third) || !text_dates_cont(fourth)) {
        return false;
    }
    if ((first == 0xF0u && second < 0x90u) || (first == 0xF4u && second > 0x8Fu)) {
        return false;
    }
    *point = ((uint32_t)(first & 0x07u) << 18) | ((uint32_t)(second & 0x3Fu) << 12) |
             ((uint32_t)(third & 0x3Fu) << 6) | (uint32_t)(fourth & 0x3Fu);
    *width = 4u;
    return true;
}

bool text_dates_decode_raw(core_str_t text, size_t pos, uint32_t *point, size_t *width) {
    if (pos >= text.len) return false;
    uint8_t first = text_dates_raw_byte(text, pos);
    if (first < 0x80u) {
        *point = first;
        *width = 1u;
        return true;
    }
    if (first >= 0xC2u && first <= 0xDFu) return text_dates_decode_two(text, pos, point, width);
    if (first >= 0xE0u && first <= 0xEFu) return text_dates_decode_three(text, pos, point, width);
    if (first >= 0xF0u && first <= 0xF4u) return text_dates_decode_four(text, pos, point, width);
    return false;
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
    if (point >= 'A' && point <= 'Z') {
        return point + 0x20u;
    }
    if (point >= 0x0410u && point <= 0x042Fu) {
        return point + 0x20u;
    }
    if (point == 0x0401u) {
        return 0x0451u;
    }
    if (point == 0x00C4u) return 0x00E4u;
    return point;
}

bool text_dates_is_letter_point(uint32_t point) {
    if ((point >= 'A' && point <= 'Z') || (point >= 'a' && point <= 'z')) {
        return true;
    }
    if (point >= 0x00C0u && point <= 0x024Fu) {
        return point != 0x00D7u && point != 0x00F7u;
    }
    if (point >= 0x0370u && point <= 0x052Fu) {
        return true;
    }
    return false;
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

static bool text_dates_prev_point(text_dates_ctx *ctx, size_t pos, uint32_t *point, size_t *width) {
    for (size_t back = 1u; back <= 4u && back <= pos; back++) {
        size_t found = 0u;
        if (text_dates_decode_raw(ctx->text, pos - back, point, &found) && found == back) {
            *width = back;
            return true;
        }
    }
    if (pos == 0u) {
        return false;
    }
    *point = text_dates_raw_byte(ctx->text, pos - 1u);
    *width = 1u;
    return false;
}

static bool text_dates_left_punct(uint32_t point) {
    if (point >= 0x2010u && point <= 0x2015u) return true;
    if (point == 0x2212u || point == 0x0024u) return true;
    return point == '.' || point == '/' || point == ':' || point == '-' || point == '+';
}

static bool text_dates_left_forbidden(uint32_t point, bool valid) {
    if (!valid) {
        if (point < 0x80u && text_dates_left_punct(point)) return true;
        return false;
    }
    if (text_dates_is_letter_point(point) || text_dates_is_currency_point(point)) return true;
    return text_dates_left_punct(point);
}

size_t text_dates_joint(text_dates_ctx *ctx, size_t pos) {
    uint8_t byte = text_dates_byte(ctx, pos);
    if (byte == '-' || byte == '/') return pos + 1u;
    if (byte != 0xE2u || text_dates_byte(ctx, pos + 1u) != 0x80u) return 0u;
    uint8_t third = text_dates_byte(ctx, pos + 2u);
    return third == 0x93u || third == 0x94u ? pos + 3u : 0u;
}

bool text_dates_left_ok(text_dates_ctx *ctx, size_t pos) {
    if (pos == 0u || pos == ctx->joined_at) return true;
    uint32_t point = 0u;
    size_t width = 0u;
    bool valid = text_dates_prev_point(ctx, pos, &point, &width);
    ctx->out->looks += (uint64_t)width;
    if (!valid) return !text_dates_left_forbidden(point, false);
    if (width == 1u && point >= (uint32_t)'0' && point <= (uint32_t)'9') return false;
    return !text_dates_left_forbidden(point, true);
}

static bool text_dates_right_invalid_forbidden(uint32_t point) {
    if (point >= 0x80u) return false;
    return text_dates_point_is_digit(point) || text_dates_point_is_ascii_alpha(point) || point == '/';
}

static bool text_dates_right_forbidden(uint32_t point, bool valid, size_t width) {
    if (!valid) return text_dates_right_invalid_forbidden(point);
    if (text_dates_is_letter_point(point)) return true;
    if (width == 1u) return text_dates_point_is_digit(point) || point == '/';
    return false;
}

bool text_dates_right_ok(text_dates_ctx *ctx, size_t pos) {
    if (pos >= ctx->text.len) {
        return true;
    }
    uint32_t point = 0u;
    size_t width = 0u;
    bool valid = text_dates_decode_raw(ctx->text, pos, &point, &width);
    ctx->out->looks += (uint64_t)width;
    if (valid && point == ':') return !text_dates_is_digit(text_dates_byte(ctx, pos + 1u));
    if (valid && point == '/') return text_dates_date_follows(ctx, pos + 1u);
    return !text_dates_right_forbidden(point, valid, width);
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
    bool valid = text_dates_decode(ctx, pos, &point, &width);
    if (!valid) {
        return true;
    }
    if (text_dates_is_letter_point(point)) {
        return false;
    }
    return !(point >= (uint32_t)'0' && point <= (uint32_t)'9');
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
