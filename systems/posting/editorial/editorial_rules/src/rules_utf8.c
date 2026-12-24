#include "lib/fmt/jutf8/jutf8.h"
#include "systems/posting/editorial/editorial_rules/src/rules_internal.h"

enum {
    UTF8_ASCII_LIMIT = 0x80,
    UTF8_CONT_MASK = 0x3F,
    UTF8_CONT_LOW = 0x80,
    UTF8_CONT_HIGH = 0xBF,
    CYRILLIC_UPPER_FIRST = 0x0410,
    CYRILLIC_UPPER_LAST = 0x042F,
    CYRILLIC_BLOCK_FIRST = 0x0400,
    CYRILLIC_BLOCK_LAST = 0x04FF,
};

static size_t lead_width(uint8_t first) {
    if (first < UTF8_ASCII_LIMIT) {
        return 1;
    }
    if (first >= 0xC2 && first <= 0xDF) {
        return 2;
    }
    if (first >= 0xE0 && first <= 0xEF) {
        return 3;
    }
    if (first >= 0xF0 && first <= 0xF4) {
        return 4;
    }
    return 0;
}

static bool second_byte_valid(uint8_t first, uint8_t second) {
    uint8_t low = first == 0xE0 ? 0xA0 : (first == 0xF0 ? 0x90 : UTF8_CONT_LOW);
    uint8_t high = first == 0xED ? 0x9F : (first == 0xF4 ? 0x8F : UTF8_CONT_HIGH);
    return second >= low && second <= high;
}

static uint32_t decode_multi(const uint8_t *bytes, size_t width) {
    uint32_t value = 0;
    if (width == 2) {
        value = (uint32_t)(bytes[0] & 0x1Fu);
    } else if (width == 3) {
        value = (uint32_t)(bytes[0] & 0x0Fu);
    } else {
        value = (uint32_t)(bytes[0] & 0x07u);
    }
    for (size_t index = 1; index < width; index++) {
        value = (value << 6u) | (uint32_t)(bytes[index] & UTF8_CONT_MASK);
    }
    return value;
}

static bool tail_bytes_valid(const uint8_t *bytes, size_t width) {
    if (!second_byte_valid(bytes[0], bytes[1])) {
        return false;
    }
    for (size_t index = 2; index < width; index++) {
        if (bytes[index] < UTF8_CONT_LOW || bytes[index] > UTF8_CONT_HIGH) {
            return false;
        }
    }
    return true;
}

size_t rules_utf8_next(const uint8_t *bytes, size_t length, size_t offset, uint32_t *codepoint) {
    size_t width = 0;
    if (bytes == NULL || offset >= length) {
        return 0;
    }
    width = lead_width(bytes[offset]);
    if (width == 0 || width > length - offset) {
        return 0;
    }
    if (width == 1) {
        *codepoint = bytes[offset];
        return 1;
    }
    if (!tail_bytes_valid(bytes + offset, width)) {
        return 0;
    }
    *codepoint = decode_multi(bytes + offset, width);
    return width;
}

bool rules_utf8_validate(const uint8_t *bytes, size_t length, size_t *bad_offset) {
    size_t offset = 0;
    if (length > 0 && bytes == NULL) {
        *bad_offset = 0;
        return false;
    }
    while (offset < length) {
        uint32_t codepoint = 0;
        size_t width = rules_utf8_next(bytes, length, offset, &codepoint);
        if (width == 0) {
            *bad_offset = offset;
            return false;
        }
        offset += width;
    }
    return true;
}

uint32_t rules_fold_cp(uint32_t codepoint) {
    if (codepoint >= 'A' && codepoint <= 'Z') {
        return codepoint + 0x20u;
    }
    if (codepoint >= CYRILLIC_UPPER_FIRST && codepoint <= CYRILLIC_UPPER_LAST) {
        return codepoint + 0x20u;
    }
    return codepoint;
}

bool rules_is_word_cp(uint32_t codepoint) {
    if ((codepoint >= 'A' && codepoint <= 'Z') || (codepoint >= 'a' && codepoint <= 'z')) {
        return true;
    }
    if ((codepoint >= '0' && codepoint <= '9') || codepoint == '_') {
        return true;
    }
    return codepoint >= CYRILLIC_BLOCK_FIRST && codepoint <= CYRILLIC_BLOCK_LAST;
}

size_t rules_sign_at(rules_span text, size_t offset, bool *wide) {
    uint32_t codepoint = 0;
    size_t width = rules_utf8_next(text.bytes, text.length, offset, &codepoint);
    if (width == 0) return 0;
    json_utf8_blank_kind kind = json_utf8_blank(text.bytes + offset, width);
    *wide = kind == JSON_UTF8_BLANK_WIDE;
    if (kind != JSON_UTF8_NOT_BLANK) return width;
    return json_utf8_hidden(text.bytes + offset, width) ? width : 0;
}

rules_signs rules_signs_from(rules_span text, size_t offset) {
    rules_signs run = {.end = offset};
    bool wide = false;
    for (size_t width = rules_sign_at(text, run.end, &wide); width != 0; width = rules_sign_at(text, run.end, &wide)) {
        run.end += width;
        run.any = true;
        run.wide = run.wide || wide;
    }
    return run;
}

size_t rules_narrow_skip(rules_span text, size_t offset) {
    size_t cursor = offset;
    bool wide = false;
    for (size_t width = rules_sign_at(text, cursor, &wide); width != 0 && !wide; width = rules_sign_at(text, cursor, &wide)) {
        cursor += width;
    }
    return cursor;
}

bool rules_prev_is_word(const uint8_t *bytes, size_t offset) {
    size_t start = offset;
    uint32_t codepoint = 0;
    if (offset == 0) {
        return false;
    }
    start -= 1u;
    while (start > 0 && (bytes[start] & 0xC0u) == 0x80u) {
        start -= 1u;
    }
    if (rules_utf8_next(bytes, offset, start, &codepoint) == 0) {
        return false;
    }
    return rules_is_word_cp(codepoint);
}

bool rules_terms_equal(rules_span left, rules_span right) {
    size_t left_off = 0;
    size_t right_off = 0;
    while (left_off < left.length && right_off < right.length) {
        uint32_t left_cp = 0;
        uint32_t right_cp = 0;
        size_t left_w = rules_utf8_next(left.bytes, left.length, left_off, &left_cp);
        size_t right_w = rules_utf8_next(right.bytes, right.length, right_off, &right_cp);
        if (left_w == 0 || right_w == 0 || rules_fold_cp(left_cp) != rules_fold_cp(right_cp)) {
            return false;
        }
        left_off += left_w;
        right_off += right_w;
    }
    return left_off == left.length && right_off == right.length;
}
