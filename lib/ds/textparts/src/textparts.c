#include "lib/ds/textparts/textparts.h"

#include <string.h>

enum {
    TEXTPARTS_MAX_TEXT = TEXTPARTS_MAX_PARTS * TEXTPARTS_PART_BYTES,
    UTF8_CONTINUATION_MIN = 0x80,
    UTF8_CONTINUATION_MAX = 0xBF,
    UTF8_ASCII_LIMIT = 0x80,
    UTF8_TWO_BYTE_LEAD_MIN = 0xC2,
    UTF8_TWO_BYTE_LEAD_MAX = 0xDF,
    UTF8_THREE_BYTE_LEAD_MIN = 0xE0,
    UTF8_THREE_BYTE_LEAD_MAX = 0xEF,
    UTF8_THREE_BYTE_OVERLONG_SECOND_MIN = 0xA0,
    UTF8_SURROGATE_LEAD = 0xED,
    UTF8_SURROGATE_SECOND_MAX = 0x9F,
    UTF8_FOUR_BYTE_LEAD_MIN = 0xF0,
    UTF8_FOUR_BYTE_LEAD_MAX = 0xF4,
    UTF8_FOUR_BYTE_OVERLONG_SECOND_MIN = 0x90,
    UTF8_BEYOND_MAX_LEAD = UTF8_FOUR_BYTE_LEAD_MAX,
    UTF8_BEYOND_MAX_SECOND_MAX = 0x8F,
    UTF8_TWO_BYTES = 2,
    UTF8_THREE_BYTES = 3,
    UTF8_FOUR_BYTES = 4
};

static bool in_range(unsigned char c, unsigned char lo, unsigned char hi) {
    return c >= lo && c <= hi;
}

static size_t lead_len(unsigned char c, unsigned char *lo, unsigned char *hi) {
    *lo = UTF8_CONTINUATION_MIN;
    *hi = UTF8_CONTINUATION_MAX;
    if (c < UTF8_ASCII_LIMIT) {
        return 1;
    }
    if (in_range(c, UTF8_TWO_BYTE_LEAD_MIN, UTF8_TWO_BYTE_LEAD_MAX)) {
        return UTF8_TWO_BYTES;
    }
    if (in_range(c, UTF8_THREE_BYTE_LEAD_MIN, UTF8_THREE_BYTE_LEAD_MAX)) {
        *lo = (c == UTF8_THREE_BYTE_LEAD_MIN) ? UTF8_THREE_BYTE_OVERLONG_SECOND_MIN : UTF8_CONTINUATION_MIN;
        *hi = (c == UTF8_SURROGATE_LEAD) ? UTF8_SURROGATE_SECOND_MAX : UTF8_CONTINUATION_MAX;
        return UTF8_THREE_BYTES;
    }
    if (in_range(c, UTF8_FOUR_BYTE_LEAD_MIN, UTF8_FOUR_BYTE_LEAD_MAX)) {
        *lo = (c == UTF8_FOUR_BYTE_LEAD_MIN) ? UTF8_FOUR_BYTE_OVERLONG_SECOND_MIN : UTF8_CONTINUATION_MIN;
        *hi = (c == UTF8_BEYOND_MAX_LEAD) ? UTF8_BEYOND_MAX_SECOND_MAX : UTF8_CONTINUATION_MAX;
        return UTF8_FOUR_BYTES;
    }
    return 0;
}

static size_t utf8_char_len(const char *s, size_t avail) {
    const unsigned char *p = (const unsigned char *)s;
    unsigned char lo, hi;
    size_t len = lead_len(p[0], &lo, &hi);
    size_t k;
    if (len == 0 || len > avail) {
        return 0;
    }
    if (len >= UTF8_TWO_BYTES && !in_range(p[1], lo, hi)) {
        return 0;
    }
    for (k = UTF8_TWO_BYTES; k < len; k++) {
        if (!in_range(p[k], UTF8_CONTINUATION_MIN, UTF8_CONTINUATION_MAX)) {
            return 0;
        }
    }
    return len;
}

static bool whole_utf8(const char *s, size_t len) {
    size_t pos = 0;
    while (pos < len) {
        size_t c = utf8_char_len(s + pos, len - pos);
        if (c == 0) {
            return false;
        }
        pos += c;
    }
    return true;
}

static size_t part_bytes_at(core_str_t text, size_t pos) {
    size_t used = 0;
    while (pos + used < text.len) {
        size_t c = utf8_char_len(text.ptr + pos + used, text.len - pos - used);
        if (c == 0 || used + c > TEXTPARTS_PART_BYTES) {
            break;
        }
        used += c;
    }
    return used;
}

size_t textparts_count(core_str_t text) {
    size_t pos = 0;
    size_t n = 0;
    if (text.ptr == NULL || text.len == 0 || text.len > TEXTPARTS_MAX_TEXT) {
        return 0;
    }
    while (pos < text.len) {
        size_t c = part_bytes_at(text, pos);
        if (c == 0 || n == TEXTPARTS_MAX_PARTS) {
            return 0;
        }
        n++;
        pos += c;
    }
    return n;
}

bool textparts_make(core_str_t text, size_t part, textparts_part_t *out) {
    size_t n = textparts_count(text);
    size_t pos = 0;
    size_t k;
    size_t len;
    if (out == NULL || part >= n) {
        return false;
    }
    for (k = 0; k < part; k++) {
        pos += part_bytes_at(text, pos);
    }
    len = part_bytes_at(text, pos);
    memset(out, 0, sizeof *out);
    out->part = (uint8_t)part;
    out->n_parts = (uint8_t)n;
    out->len = (uint8_t)len;
    memcpy(out->text, text.ptr + pos, len);
    return true;
}

static bool tail_is_zero(const textparts_part_t *part) {
    size_t k;
    for (k = part->len; k < TEXTPARTS_PART_BYTES; k++) {
        if (part->text[k] != 0) {
            return false;
        }
    }
    return true;
}

bool textparts_part_ok(const textparts_part_t *part) {
    if (part == NULL || part->n_parts == 0 || part->part >= part->n_parts) {
        return false;
    }
    if (part->len == 0 || part->len > TEXTPARTS_PART_BYTES) {
        return false;
    }
    return tail_is_zero(part) && whole_utf8(part->text, part->len);
}

static bool follows(const textparts_state_t *state, const textparts_part_t *part) {
    if (part->part == 0) {
        return true;
    }
    return state->n_parts == part->n_parts && state->next_part == part->part;
}

static size_t start_of(const textparts_state_t *state, const textparts_part_t *part) {
    return part->part == 0 ? 0 : state->len;
}

textparts_rc_t textparts_apply(textparts_state_t *state, char *dst, size_t cap, const textparts_part_t *part) {
    size_t at;
    if (state == NULL || dst == NULL || !textparts_part_ok(part) || !follows(state, part)) {
        return TEXTPARTS_REFUSED;
    }
    at = start_of(state, part);
    if (at + part->len > cap || at + part->len > TEXTPARTS_MAX_TEXT) {
        return TEXTPARTS_REFUSED;
    }
    memcpy(dst + at, part->text, part->len);
    state->len = (uint16_t)(at + part->len);
    state->next_part = (uint8_t)(part->part + 1);
    state->n_parts = part->n_parts;
    return textparts_complete(state) ? TEXTPARTS_COMPLETE : TEXTPARTS_MORE;
}

bool textparts_complete(const textparts_state_t *state) {
    return state != NULL && state->n_parts >= 1 && state->next_part == state->n_parts;
}

core_str_t textparts_text(const textparts_state_t *state, const char *dst) {
    if (dst == NULL || !textparts_complete(state)) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){dst, state->len};
}
