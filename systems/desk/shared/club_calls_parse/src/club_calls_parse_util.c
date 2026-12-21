#include <string.h>

#include "systems/desk/shared/club_calls_parse/src/club_calls_parse_internal.h"

uint8_t club_calls_u8_of(uint32_t value) {
    uint8_t out = 0u;
    if (value > UINT8_MAX) return 0u;
    memcpy(&out, &value, sizeof out);
    return out;
}

uint16_t club_calls_u16_of(uint32_t value) {
    uint16_t out = 0u;
    if (value > UINT16_MAX) return 0u;
    memcpy(&out, &value, sizeof out);
    return out;
}

uint32_t club_calls_u32_of(size_t value) {
    uint32_t out = 0u;
    if (value > UINT32_MAX) return 0u;
    memcpy(&out, &value, sizeof out);
    return out;
}

bool club_calls_all_zero(const uint8_t *bytes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0u) return false;
    }
    return true;
}

bool club_calls_str_lit(core_str_t text, const char *lit) {
    size_t len = strlen(lit);
    return text.ptr != NULL && text.len == len && memcmp(text.ptr, lit, len) == 0;
}

uint8_t club_calls_lookup_key(const club_calls_key_row *rows, size_t count, core_str_t key) {
    for (size_t index = 0u; index < count; index++) {
        if (club_calls_str_lit(key, rows[index].name)) return rows[index].code;
    }
    return 0u;
}

static bool club_calls_hex_nibble(unsigned char byte, uint8_t *nibble) {
    if (byte >= 48u && byte <= 57u) {
        *nibble = club_calls_u8_of((uint32_t)byte - 48u);
        return true;
    }
    if (byte >= 97u && byte <= 102u) {
        *nibble = club_calls_u8_of((uint32_t)byte - 87u);
        return true;
    }
    if (byte >= 65u && byte <= 70u) {
        *nibble = club_calls_u8_of((uint32_t)byte - 55u);
        return true;
    }
    return false;
}

bool club_calls_hex_decode(core_str_t text, uint8_t *dst, size_t expected_bytes) {
    if (text.ptr == NULL || text.len != expected_bytes * 2u) return false;
    for (size_t index = 0; index < expected_bytes; index++) {
        uint8_t high = 0u;
        uint8_t low = 0u;
        if (!club_calls_hex_nibble((unsigned char)text.ptr[index * 2u], &high) ||
            !club_calls_hex_nibble((unsigned char)text.ptr[index * 2u + 1u], &low)) return false;
        dst[index] = club_calls_u8_of(((uint32_t)high << 4u) | low);
    }
    return true;
}

bool club_calls_parse_u64(core_str_t text, uint64_t *value) {
    uint64_t accum = 0u;
    if (text.ptr == NULL || text.len == 0u || text.len > 20u) return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        uint64_t digit;
        if (byte < 48u || byte > 57u) return false;
        digit = (uint64_t)(byte - 48u);
        if (accum > (UINT64_MAX - digit) / 10u) return false;
        accum = accum * 10u + digit;
    }
    *value = accum;
    return true;
}

bool club_calls_parse_i64(core_str_t text, int64_t *value) {
    bool negative = false;
    size_t start = 0u;
    uint64_t magnitude = 0u;
    uint64_t limit = (uint64_t)INT64_MAX;
    if (text.ptr == NULL || text.len == 0u) return false;
    if (text.ptr[0] == '-') {
        negative = true;
        start = 1u;
        limit += 1u;
    }
    if (!club_calls_parse_u64((core_str_t){text.ptr + start, text.len - start}, &magnitude) || magnitude > limit) return false;
    *value = (negative && magnitude == (uint64_t)INT64_MAX + 1u) ? INT64_MIN : (negative ? -(int64_t)magnitude : (int64_t)magnitude);
    return true;
}
