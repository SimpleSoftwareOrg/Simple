#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/hex.h"
#include "lib/base/core/parse.h"

static void the_high_half_stands_first_in_small_letters(ctest_t *t) {
    static const unsigned char bytes[] = {0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF};
    char text[2 * sizeof bytes];
    core_hex_write(text, bytes, sizeof bytes);
    CHECK(t, memcmp(text, "0123456789abcdef", sizeof text) == 0);
}

static void it_writes_twice_the_count_and_no_more(ctest_t *t) {
    static const unsigned char bytes[] = {0xFF, 0x00, 0x7F};
    char text[] = "........";
    core_hex_write(text + 1, bytes, 2);
    CHECK(t, strcmp(text, ".ff00...") == 0);
    core_hex_write(text, bytes, 0);
    CHECK(t, strcmp(text, ".ff00...") == 0);
}

static void every_byte_comes_back_from_its_two_digits(ctest_t *t) {
    for (uint32_t value = 0; value <= UINT8_MAX; value++) {
        const unsigned char byte = value & UINT8_MAX;
        char pair[2];
        core_hex_write(pair, &byte, 1);
        CHECK(t, core_parse_hex_nibble(pair[0]) * 16 + core_parse_hex_nibble(pair[1]) == (int)value);
    }
}

CTEST_SUITE("hex",
    {"the_high_half_stands_first_in_small_letters", the_high_half_stands_first_in_small_letters},
    {"it_writes_twice_the_count_and_no_more", it_writes_twice_the_count_and_no_more},
    {"every_byte_comes_back_from_its_two_digits", every_byte_comes_back_from_its_two_digits})
