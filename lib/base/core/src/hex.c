#include "lib/base/core/hex.h"

enum { SIGNS_OF_BYTE = 2, HALF_BITS = 4, HALF_MOST = 15 };

void core_hex_write(char *out, const unsigned char *bytes, size_t count) {
    static const char digits[] = "0123456789abcdef";
    for (size_t place = 0; place < count; place++) {
        char *pair = out + place * SIGNS_OF_BYTE;
        pair[0] = digits[bytes[place] >> HALF_BITS];
        pair[1] = digits[bytes[place] & HALF_MOST];
    }
}
