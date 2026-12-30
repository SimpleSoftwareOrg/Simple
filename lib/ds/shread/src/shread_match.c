#include <string.h>

#include "lib/ds/shread/src/shread_internal.h"

enum { PATTERN_MOST = 255, BEHIND_RANGE_FROM_DASH = 2, HIGH_FROM_LOW = 2, ESCAPED_SIGN = sizeof "\\*" - 1 };

static size_t class_begin(core_str_t pattern, size_t open) {
    size_t index = open + 1u;
    return index < pattern.len && (pattern.ptr[index] == '!' || pattern.ptr[index] == '^') ? index + 1u : index;
}

static size_t class_end(core_str_t pattern, size_t open) {
    size_t index = class_begin(pattern, open) + 1u;
    while (index < pattern.len && pattern.ptr[index] != ']') index++;
    return index;
}

static bool range_ok(core_str_t pattern, size_t dash, size_t end) {
    uint8_t low = shread_byte(pattern, dash - 1u);
    uint8_t high = shread_byte(pattern, dash + 1u);
    shread_letter letter = shread_letter_of(low);
    if (letter == SHREAD_NO_LETTER || letter != shread_letter_of(high) || low > high) return false;
    return dash + BEHIND_RANGE_FROM_DASH >= end || pattern.ptr[dash + BEHIND_RANGE_FROM_DASH] != '-';
}

static bool class_ok(core_str_t pattern, size_t open) {
    size_t begin = class_begin(pattern, open);
    size_t end = class_end(pattern, open);
    if (end >= pattern.len) return false;
    for (size_t index = begin; index < end; index++) {
        if (pattern.ptr[index] == '\\' || pattern.ptr[index] == '[') return false;
        bool dash = pattern.ptr[index] == '-' && index != begin && index + 1u != end;
        if (dash && !range_ok(pattern, index, end)) return false;
    }
    return true;
}

bool shread_pattern_ok(core_str_t pattern) {
    if (pattern.len > PATTERN_MOST) return false;
    for (size_t index = 0; index < pattern.len; index++) {
        if (pattern.ptr[index] == '\\') {
            index++;
            if (index == pattern.len) return false;
        } else if (pattern.ptr[index] == '[') {
            if (!class_ok(pattern, index)) return false;
            index = class_end(pattern, index);
        }
    }
    return true;
}

static uint8_t folded(uint8_t byte, bool fold) {
    static const uint8_t small[] = "abcdefghijklmnopqrstuvwxyz";
    return fold && shread_letter_of(byte) == SHREAD_LARGE ? small[byte - 'A'] : byte;
}

static bool in_class(core_str_t pattern, size_t open, uint8_t byte, bool fold) {
    size_t begin = class_begin(pattern, open);
    size_t end = class_end(pattern, open);
    bool found = false;
    for (size_t index = begin; index < end; index++) {
        uint8_t low = folded(shread_byte(pattern, index), fold);
        uint8_t high = low;
        if (index + HIGH_FROM_LOW < end && pattern.ptr[index + 1u] == '-') {
            index += HIGH_FROM_LOW;
            high = folded(shread_byte(pattern, index), fold);
        }
        found = found || (byte >= low && byte <= high);
    }
    return found == (begin == open + 1u);
}

static size_t match_one(core_str_t pattern, size_t sign, uint8_t byte, bool fold) {
    if (sign >= pattern.len) return 0;
    uint8_t wanted = shread_byte(pattern, sign);
    byte = folded(byte, fold);
    if (wanted == '?') return 1;
    if (wanted == '[') return in_class(pattern, sign, byte, fold) ? class_end(pattern, sign) + 1u - sign : 0;
    if (wanted == '\\') return folded(shread_byte(pattern, sign + 1u), fold) == byte ? ESCAPED_SIGN : 0;
    return folded(wanted, fold) == byte ? 1 : 0;
}

static size_t behind_stars(core_str_t pattern, size_t sign) {
    while (sign < pattern.len && pattern.ptr[sign] == '*') sign++;
    return sign;
}

bool shread_match(core_str_t pattern, core_str_t text, bool fold) {
    size_t sign = 0;
    size_t star = CORE_NPOS;
    size_t from = 0;
    size_t index = 0;
    while (index < text.len) {
        size_t behind = behind_stars(pattern, sign);
        size_t taken = match_one(pattern, behind, shread_byte(text, index), fold);
        if (behind != sign) {
            star = behind;
            from = index;
        }
        if (taken == 0 && star == CORE_NPOS) return false;
        from += taken == 0 ? 1u : 0u;
        index = taken == 0 ? from : index + 1u;
        sign = taken == 0 ? star : behind + taken;
    }
    return behind_stars(pattern, sign) == pattern.len;
}
