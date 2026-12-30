#include <string.h>

#include "lib/ds/textfind/textfind.h"
#include "lib/fmt/jutf8/jutf8.h"

enum {
    ASCII_CASE_GAP = 0x20,
    CYRILLIC_LEAD = 0xD0,
    CYRILLIC_NEXT_LEAD = 0xD1,
    ROW_SPAN = 0x0F,
    ROW_EXTRA = 0x80,
    ROW_UPPER_LOW = 0x90,
    ROW_UPPER_HIGH = 0xA0,
    EXTRA_GAP = 0x10,
    UPPER_LOW_GAP = 0x20,
    UPPER_HIGH_GAP = 0x20,
    CONTINUATION_LOW = 0x80,
    CONTINUATION_HIGH = 0xBF
};

typedef struct textfind_pattern {
    core_str_t needle;
    uint32_t count;
    unsigned char fallback[TEXTFIND_NEEDLE_MAX];
} textfind_pattern;

static unsigned char byte_at(core_str_t text, size_t position) {
    return (unsigned char)text.ptr[position];
}

static bool continuation(unsigned char byte) {
    return byte >= CONTINUATION_LOW && byte <= CONTINUATION_HIGH;
}

static size_t char_length(core_str_t text, size_t position) {
    if (byte_at(text, position) < UTF8_ONE_BYTE_LIMIT) return 1;
    return json_utf8_seq_len((const unsigned char *)text.ptr + position, text.len - position);
}

static bool utf8_valid(core_str_t text) {
    size_t position = 0;
    while (position < text.len) {
        size_t length = char_length(text, position);
        if (length == 0) return false;
        position += length;
    }
    return true;
}

static bool usable(core_str_t text, size_t most) {
    if (text.len > most) return false;
    if (text.len > 0 && text.ptr == NULL) return false;
    return text.len == 0 || utf8_valid(text);
}

static bool in_row(unsigned char byte, unsigned char first) {
    return byte >= first && byte <= first + ROW_SPAN;
}

static unsigned char shifted(unsigned char byte, unsigned char gap, bool upward) {
    unsigned char result = byte;
    if (upward) result += gap;
    if (!upward) result -= gap;
    return result;
}

static unsigned char folded_lead(unsigned char lead, unsigned char next) {
    if (lead >= 'A' && lead <= 'Z') return shifted(lead, ASCII_CASE_GAP, true);
    if (lead != CYRILLIC_LEAD) return lead;
    return in_row(next, ROW_EXTRA) || in_row(next, ROW_UPPER_HIGH) ? CYRILLIC_NEXT_LEAD : CYRILLIC_LEAD;
}

static unsigned char folded_second(unsigned char lead, unsigned char second) {
    if (lead != CYRILLIC_LEAD) return second;
    if (in_row(second, ROW_EXTRA)) return shifted(second, EXTRA_GAP, true);
    if (in_row(second, ROW_UPPER_LOW)) return shifted(second, UPPER_LOW_GAP, true);
    if (in_row(second, ROW_UPPER_HIGH)) return shifted(second, UPPER_HIGH_GAP, false);
    return second;
}

static unsigned char folded_at(core_str_t text, size_t position) {
    unsigned char byte = byte_at(text, position);
    if (continuation(byte) && position > 0) return folded_second(byte_at(text, position - 1u), byte);
    if (position + 1u < text.len) return folded_lead(byte, byte_at(text, position + 1u));
    return folded_lead(byte, 0);
}

bool textfind_fold(core_str_t text, char *out, uint32_t cap, uint32_t *written) {
    if (out == NULL || written == NULL || text.len > cap || !usable(text, TEXTFIND_POOL_MAX)) return false;
    uint32_t position = 0;
    while (position < text.len) {
        unsigned char folded = folded_at(text, position);
        memcpy(out + position, &folded, 1);
        position++;
    }
    *written = position;
    return true;
}

static unsigned char pattern_byte(const textfind_pattern *pattern, size_t index) {
    return folded_at(pattern->needle, index);
}

static bool pattern_step(const textfind_pattern *pattern, unsigned char *state, unsigned char byte) {
    unsigned char current = *state;
    while (current > 0 && byte != pattern_byte(pattern, current)) current = pattern->fallback[current - 1u];
    if (byte != pattern_byte(pattern, current)) {
        *state = 0;
        return false;
    }
    if (current + 1u == pattern->count) {
        *state = pattern->fallback[current];
        return true;
    }
    current++;
    *state = current;
    return false;
}

static void pattern_make(core_str_t needle, textfind_pattern *pattern) {
    unsigned char state = 0;
    uint32_t index = 1;
    pattern->needle = needle;
    pattern->count = UINT32_MAX;
    pattern->fallback[0] = 0;
    while (index < needle.len) {
        if (!pattern_step(pattern, &state, pattern_byte(pattern, index))) pattern->fallback[index] = state;
        index++;
    }
    pattern->count = index;
}

static uint32_t pattern_scan(core_str_t pool, const textfind_pattern *pattern, uint32_t *offsets, uint32_t cap) {
    uint32_t hits = 0;
    unsigned char state = 0;
    for (uint32_t position = 0; position < pool.len && hits < cap; position++) {
        if (!pattern_step(pattern, &state, folded_at(pool, position))) continue;
        offsets[hits] = position + 1u - pattern->count;
        hits++;
    }
    return hits;
}

uint32_t textfind_all(core_str_t pool, core_str_t needle, uint32_t *offsets, uint32_t cap) {
    textfind_pattern pattern;
    if (offsets == NULL || cap == 0 || cap > TEXTFIND_OFFSETS_MAX || needle.len == 0) return 0;
    if (!usable(needle, TEXTFIND_NEEDLE_MAX) || !usable(pool, TEXTFIND_POOL_MAX)) return 0;
    pattern_make(needle, &pattern);
    return pattern_scan(pool, &pattern, offsets, cap);
}

bool textfind_contains(core_str_t hay, core_str_t needle) {
    uint32_t offset = 0;
    return textfind_all(hay, needle, &offset, 1) == 1u;
}
