#include "lib/base/core/parse.h"

#include "lib/base/core/units.h"

enum { HEX_LETTER_A = 0xA };

static bool parse_u64_digits(core_str_t s, uint64_t *out) {
    uint64_t v = 0;
    if (s.len == 0) return false;
    for (size_t i = 0; i < s.len; i++) {
        unsigned char c = (unsigned char)s.ptr[i];
        uint64_t d;
        if (c < '0' || c > '9') return false;
        d = (uint64_t)(c - '0');
        if (v > (UINT64_MAX - d) / CORE_DECIMAL_BASE) return false;
        v = v * CORE_DECIMAL_BASE + d;
    }
    *out = v;
    return true;
}

bool core_parse_u64(core_str_t s, uint64_t *out) {
    return out != NULL && parse_u64_digits(s, out);
}

int32_t core_parse_hex_nibble(char c) {
    unsigned char u = (unsigned char)c;
    if (u >= '0' && u <= '9') {
        return (int)(u - '0');
    }
    if (u >= 'a' && u <= 'f') {
        return (int)(u - 'a') + HEX_LETTER_A;
    }
    if (u >= 'A' && u <= 'F') {
        return (int)(u - 'A') + HEX_LETTER_A;
    }
    return -1;
}

char core_ascii_lower(char c) {
    unsigned char byte = (unsigned char)c;
    if (byte >= 'A' && byte <= 'Z') {
        return (byte - 'A' + 'a') & INT8_MAX;
    }
    return c;
}
