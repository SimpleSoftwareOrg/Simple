#include "lib/base/core/hex.h"

#include "lib/base/core/parse.h"

enum { HALF_BITS = 4, HALF_MOST = 15 };

void core_hex_write(char *out, const unsigned char *bytes, size_t count) {
    static const char digits[] = "0123456789abcdef";
    for (size_t place = 0; place < count; place++) {
        char *pair = out + place * CORE_HEX_SIGNS_OF_BYTE;
        pair[0] = digits[bytes[place] >> HALF_BITS];
        pair[1] = digits[bytes[place] & HALF_MOST];
    }
}

static bool small_digit(char sign, uint32_t *half) {
    int32_t value = core_parse_hex_nibble(sign);
    if (value < 0 || core_ascii_lower(sign) != sign) return false;
    *half = value & HALF_MOST;
    return true;
}

bool core_hex_read(unsigned char *out, core_str_t text, size_t count) {
    uint32_t high = 0;
    uint32_t low = 0;
    if (text.ptr == NULL || out == NULL || text.len % CORE_HEX_SIGNS_OF_BYTE != 0 || text.len / CORE_HEX_SIGNS_OF_BYTE != count) return false;
    for (size_t place = 0; place < count; place++) {
        const char *pair = text.ptr + place * CORE_HEX_SIGNS_OF_BYTE;
        if (!small_digit(pair[0], &high) || !small_digit(pair[1], &low)) return false;
        out[place] = (high << HALF_BITS | low) & UINT8_MAX;
    }
    return true;
}
