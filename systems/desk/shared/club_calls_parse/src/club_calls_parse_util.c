#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/parse.h"
#include "systems/desk/shared/club_calls_parse/src/club_calls_parse_internal.h"

enum { HEX_DIGIT_BITS = 4, U64_DIGITS_MAX = sizeof "18446744073709551615" - 1 };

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

bool club_calls_hex_decode(core_str_t text, uint8_t *dst, size_t expected_bytes) {
    if (text.ptr == NULL || text.len != expected_bytes * CORE_HEX_SIGNS_OF_BYTE) return false;
    for (size_t index = 0; index < expected_bytes; index++) {
        const char *pair = text.ptr + index * CORE_HEX_SIGNS_OF_BYTE;
        int32_t high = core_parse_hex_nibble(pair[0]);
        int32_t low = core_parse_hex_nibble(pair[1]);
        if (high < 0 || low < 0) return false;
        dst[index] = (high << HEX_DIGIT_BITS | low) & UINT8_MAX;
    }
    return true;
}

bool club_calls_parse_u64(core_str_t text, uint64_t *value) {
    if (text.ptr == NULL || text.len > U64_DIGITS_MAX) return false;
    return core_parse_u64(text, value);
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
