#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/pressbody/pressbody.h"

enum {
    PRESSBODY_BIT_TAP = 1u << 0,
    PRESSBODY_BIT_THING = 1u << 1,
    PRESSBODY_BIT_SEEN = 1u << 2,
    PRESSBODY_BIT_NUMBER = 1u << 3,
    PRESSBODY_BIT_YES = 1u << 4,
    PRESSBODY_BIT_NO = 1u << 5,
    PRESSBODY_BIT_NEXT = 1u << 6,
    PRESSBODY_BIT_WHO = 1u << 7,
    PRESSBODY_BIT_FIELDS = 1u << 8,
    PRESSBODY_MEMBERS_MAX = 5,
    PRESSBODY_FORM_BITS = (PRESSBODY_BIT_WHO - 1u) | PRESSBODY_BIT_FIELDS,
    PRESSBODY_MASK_TAP = PRESSBODY_BIT_TAP | PRESSBODY_BIT_THING | PRESSBODY_BIT_SEEN | PRESSBODY_BIT_NUMBER,
    PRESSBODY_MASK_FILLED = PRESSBODY_BIT_TAP | PRESSBODY_BIT_FIELDS | PRESSBODY_BIT_NUMBER,
    PRESSBODY_FIELDS_DEPTH = 2,
    PRESSBODY_FIRST_SIGN = 0x20,
    PRESSBODY_HEX_BASE = 16,
    PRESSBODY_HEX_BAD = 16
};

typedef struct pressbody_cursor {
    const unsigned char *bytes;
    size_t len;
    size_t pos;
} pressbody_cursor;

typedef struct pressbody_span {
    const unsigned char *bytes;
    size_t len;
} pressbody_span;

static bool pressbody_is_space(unsigned char code) {
    return code == ' ' || code == '\t' || code == '\n' || code == '\r';
}

static bool pressbody_is_tap(unsigned char code) {
    return (code >= 'a' && code <= 'z') || (code >= '0' && code <= '9') || code == '_' || code == '.';
}

static bool pressbody_is_label(unsigned char code) {
    return (code >= 'A' && code <= 'Z') || pressbody_is_tap(code) || code == '-' || code == ':';
}

static uint8_t pressbody_hex_value(unsigned char code) {
    if (code >= '0' && code <= '9') {
        uint8_t value = code - '0';
        return value;
    }
    if (code >= 'a' && code <= 'f') {
        uint8_t value = code - 'a';
        return value + 10u;
    }
    return PRESSBODY_HEX_BAD;
}

static void pressbody_skip_space(pressbody_cursor *cursor) {
    while (cursor->pos < cursor->len && pressbody_is_space(cursor->bytes[cursor->pos])) cursor->pos++;
}

static bool pressbody_take(pressbody_cursor *cursor, unsigned char wanted) {
    pressbody_skip_space(cursor);
    if (cursor->pos >= cursor->len || cursor->bytes[cursor->pos] != wanted) return false;
    cursor->pos++;
    return true;
}

static bool pressbody_read_quoted(pressbody_cursor *cursor, pressbody_span *span) {
    size_t start;
    if (!pressbody_take(cursor, '"')) return false;
    start = cursor->pos;
    while (cursor->pos < cursor->len) {
        unsigned char code = cursor->bytes[cursor->pos];
        if (code == '\\') return false;
        if (code == '"') {
            *span = (pressbody_span){.bytes = cursor->bytes + start, .len = cursor->pos - start};
            cursor->pos++;
            return true;
        }
        cursor->pos++;
    }
    return false;
}

static uint16_t pressbody_key_bit(pressbody_span span) {
    static const char *const names[] = {"tap", "thing", "seen", "number", "yes", "no", "next", "who", "fields"};
    static const uint16_t bits[] = {PRESSBODY_BIT_TAP, PRESSBODY_BIT_THING, PRESSBODY_BIT_SEEN, PRESSBODY_BIT_NUMBER, PRESSBODY_BIT_YES,
                                    PRESSBODY_BIT_NO,  PRESSBODY_BIT_NEXT,  PRESSBODY_BIT_WHO,  PRESSBODY_BIT_FIELDS};
    for (uint8_t index = 0; index < sizeof bits / sizeof bits[0]; index++) {
        size_t word_len = strlen(names[index]);
        if (span.len == word_len && memcmp(span.bytes, names[index], word_len) == 0) return bits[index];
    }
    return 0;
}

static bool pressbody_copy_text(pressbody_span span, char *dest, uint8_t *out_len, bool tap) {
    size_t max_len = tap ? PRESSBODY_TAP_MAX : PRESSBODY_THING_MAX;
    uint8_t copied = 0;
    if (span.len > max_len || (tap && span.len < PRESSBODY_TAP_MIN)) return false;
    for (size_t index = 0; index < span.len; index++) {
        unsigned char code = span.bytes[index];
        if (tap ? !pressbody_is_tap(code) : !pressbody_is_label(code)) return false;
        copied++;
    }
    if (span.len > 0) memcpy(dest, span.bytes, span.len);
    *out_len = copied;
    return true;
}

static bool pressbody_read_hex(pressbody_span span, uint8_t *out, size_t bytes) {
    if (span.len != bytes * 2u) return false;
    for (size_t index = 0; index < bytes; index++) {
        uint8_t high = pressbody_hex_value(span.bytes[index * 2u]);
        uint8_t low = pressbody_hex_value(span.bytes[index * 2u + 1u]);
        uint32_t value;
        if (high == PRESSBODY_HEX_BAD || low == PRESSBODY_HEX_BAD) return false;
        value = (uint32_t)high * PRESSBODY_HEX_BASE + low;
        out[index] = value & UINT8_MAX;
    }
    return true;
}

static bool pressbody_read_number(pressbody_span span, uint8_t number[PRESSBODY_NUMBER_BYTES]) {
    static const uint8_t none[PRESSBODY_NUMBER_BYTES];
    return pressbody_read_hex(span, number, PRESSBODY_NUMBER_BYTES) && memcmp(number, none, sizeof none) != 0;
}

static bool pressbody_apply(pressbody *out, uint16_t bit, pressbody_span value) {
    if (bit == PRESSBODY_BIT_TAP) return pressbody_copy_text(value, out->tap, &out->tap_len, true);
    if (bit == PRESSBODY_BIT_THING) return pressbody_copy_text(value, out->thing, &out->thing_len, false);
    if (bit == PRESSBODY_BIT_SEEN) return pressbody_copy_text(value, out->seen, &out->seen_len, false);
    if (bit != PRESSBODY_BIT_WHO) return pressbody_read_number(value, out->number);
    out->has_who = 1;
    return pressbody_read_hex(value, out->who, PRESSBODY_WHO_BYTES);
}

static uint8_t pressbody_form_of(uint16_t members) {
    uint32_t seen_mask = members & PRESSBODY_FORM_BITS;
    if (seen_mask == PRESSBODY_MASK_TAP) return PRESSBODY_TAP;
    if (seen_mask == PRESSBODY_MASK_FILLED) return PRESSBODY_FILLED;
    if (seen_mask == PRESSBODY_BIT_YES) return PRESSBODY_YES;
    if (seen_mask == PRESSBODY_BIT_NO) return PRESSBODY_NO;
    if (seen_mask == PRESSBODY_BIT_NEXT) return PRESSBODY_NEXT;
    return PRESSBODY_NONE;
}

static bool pressbody_skip_string(pressbody_cursor *cursor) {
    bool escaped = false;
    cursor->pos++;
    while (cursor->pos < cursor->len) {
        unsigned char code = cursor->bytes[cursor->pos];
        if (code < PRESSBODY_FIRST_SIGN) return false;
        cursor->pos++;
        if (code == '"' && !escaped) return true;
        escaped = code == '\\' && !escaped;
    }
    return false;
}

static bool pressbody_is_control(unsigned char code) {
    return code < PRESSBODY_FIRST_SIGN && !pressbody_is_space(code);
}

static bool pressbody_is_opening(unsigned char code) {
    return code == '{' || code == '[';
}

static bool pressbody_is_closing(unsigned char code) {
    return code == '}' || code == ']';
}

static bool pressbody_skip_object(pressbody_cursor *cursor) {
    uint32_t depth = 0;
    while (cursor->pos < cursor->len) {
        unsigned char code = cursor->bytes[cursor->pos];
        if (code == '"') {
            if (!pressbody_skip_string(cursor)) return false;
            continue;
        }
        if (pressbody_is_control(code)) return false;
        if (pressbody_is_opening(code)) depth++;
        if (depth > PRESSBODY_FIELDS_DEPTH) return false;
        cursor->pos++;
        if (!pressbody_is_closing(code)) continue;
        depth--;
        if (depth == 0) return code == '}';
    }
    return false;
}

static bool pressbody_read_fields(pressbody_cursor *cursor, pressbody *out) {
    size_t start;
    pressbody_skip_space(cursor);
    start = cursor->pos;
    if (start >= cursor->len || cursor->bytes[start] != '{' || !pressbody_skip_object(cursor)) return false;
    if (cursor->pos - start > PRESSBODY_FIELDS_MAX) return false;
    memcpy(out->fields, cursor->bytes + start, cursor->pos - start);
    out->fields_len = (cursor->pos - start) & UINT16_MAX;
    return true;
}

static bool pressbody_read_pair(pressbody_cursor *cursor, pressbody *out, uint16_t *seen_mask) {
    pressbody_span key;
    pressbody_span value;
    uint16_t bit;
    if (!pressbody_read_quoted(cursor, &key)) return false;
    bit = pressbody_key_bit(key);
    if (bit == 0 || (*seen_mask & bit) != 0) return false;
    *seen_mask |= bit;
    if (!pressbody_take(cursor, ':')) return false;
    if (bit == PRESSBODY_BIT_FIELDS) return pressbody_read_fields(cursor, out);
    if (!pressbody_read_quoted(cursor, &value)) return false;
    return pressbody_apply(out, bit, value);
}

static bool pressbody_read_object(pressbody_cursor *cursor, pressbody *out) {
    uint16_t seen_mask = 0;
    if (!pressbody_take(cursor, '{')) return false;
    for (uint32_t count = 0; count < PRESSBODY_MEMBERS_MAX; count++) {
        if (!pressbody_read_pair(cursor, out, &seen_mask)) return false;
        if (pressbody_take(cursor, '}')) break;
        if (count + 1u == PRESSBODY_MEMBERS_MAX || !pressbody_take(cursor, ',')) return false;
    }
    pressbody_skip_space(cursor);
    out->form = pressbody_form_of(seen_mask);
    return cursor->pos == cursor->len && out->form != PRESSBODY_NONE;
}

bool pressbody_parse(const unsigned char *bytes, size_t len, pressbody *out) {
    pressbody_cursor cursor = {.bytes = bytes, .len = len, .pos = 0};
    if (out == NULL) return false;
    memset(out, 0, sizeof *out);
    if (bytes == NULL || len == 0) return false;
    if (pressbody_read_object(&cursor, out)) return true;
    memset(out, 0, sizeof *out);
    return false;
}
