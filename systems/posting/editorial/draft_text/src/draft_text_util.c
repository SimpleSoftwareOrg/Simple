#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/units.h"
#include "systems/posting/editorial/draft_text/draft_text.h"

uint8_t drafting_u8_of(uint32_t value) {
    uint32_t masked = value & UINT8_MAX;
    uint8_t result = 0;
    memcpy(&result, &masked, sizeof result);
    return result;
}

uint16_t drafting_u16_of(uint32_t value) {
    uint32_t masked = value & UINT16_MAX;
    uint16_t result = 0;
    memcpy(&result, &masked, sizeof result);
    return result;
}

uint32_t drafting_u32_from_size(size_t value) {
    uint32_t result = 0;
    if (value > UINT32_MAX) return UINT32_MAX;
    memcpy(&result, &value, sizeof result);
    return result;
}

int64_t drafting_time_us_to_utc(int64_t time_us) {
    int64_t seconds = time_us / CORE_MICROS_PER_SECOND;
    if (time_us < 0 && (time_us % CORE_MICROS_PER_SECOND) != 0) seconds -= 1;
    return seconds;
}

bool drafting_is_zero(const void *bytes, size_t len) {
    const uint8_t *data = bytes;
    for (size_t index = 0; index < len; index++) {
        if (data[index] != 0) return false;
    }
    return true;
}

bool drafting_valid_lang(const char lang[EDITORIAL_LANG_BYTES]) {
    unsigned char first = (unsigned char)lang[0];
    unsigned char second = (unsigned char)lang[1];
    return first >= 'a' && first <= 'z' && second >= 'a' && second <= 'z';
}

bool drafting_is_bg(const char lang[EDITORIAL_LANG_BYTES]) {
    return lang != NULL && lang[0] == 'b' && lang[1] == 'g';
}

bool drafting_valid_variant(const char *variant, size_t len) {
    if (variant == NULL || len == 0 || len > EDITORIAL_IMAGE_NAME_BYTES) return false;
    for (size_t index = 0; index < len; index++) {
        unsigned char byte = (unsigned char)variant[index];
        bool ok_char = (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '-';
        if (!ok_char) return false;
    }
    return true;
}

bool drafting_valid_tail(uint32_t expected, ev_bytes tail) {
    return tail.len == expected && (tail.len == 0 || tail.bytes != NULL);
}
