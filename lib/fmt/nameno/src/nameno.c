#include "lib/fmt/nameno/nameno.h"

enum { NUMBER_BYTES = 8, BYTE_BITS = 8, DIGIT_BITS = 4, DIGIT_MASK = 0x0F, DIGITS_PER_BYTE = 2 };

uint64_t nameno_of_digest(const uint8_t digest[SHA256_BYTES]) {
    uint64_t number = 0;
    for (size_t place = NUMBER_BYTES; place > 0u; place--) number = (number << BYTE_BITS) | digest[place - 1u];
    return number;
}

uint64_t nameno_as_cause(uint64_t number) {
    return number == 0u ? 1u : number;
}

bool nameno_is_check(uint64_t number) {
    return number != 0u;
}

bool nameno_of(core_str_t name, uint64_t *number) {
    uint8_t digest[SHA256_BYTES];
    if (number == NULL) return false;
    *number = 0;
    if (name.len == 0u || !sha256_of(name.ptr, name.len, digest)) return false;
    *number = nameno_of_digest(digest);
    return true;
}

bool nameno_cause(core_str_t name, uint64_t *number) {
    if (!nameno_of(name, number)) return false;
    *number = nameno_as_cause(*number);
    return true;
}

bool nameno_check(core_str_t name, uint64_t *number) {
    return nameno_of(name, number) && nameno_is_check(*number);
}

void nameno_hex(uint64_t number, char text[NAMENO_HEX_DIGITS]) {
    static const char digits[] = "0123456789abcdef";
    for (size_t place = 0; place < NAMENO_HEX_DIGITS; place += DIGITS_PER_BYTE) {
        text[place] = digits[(number >> DIGIT_BITS) & DIGIT_MASK];
        text[place + 1u] = digits[number & DIGIT_MASK];
        number >>= BYTE_BITS;
    }
}
