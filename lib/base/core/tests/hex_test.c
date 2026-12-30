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

static void every_byte_is_read_back_from_its_text(ctest_t *t) {
    for (uint32_t value = 0; value <= UINT8_MAX; value++) {
        const unsigned char byte = value & UINT8_MAX;
        unsigned char back = 0x5A;
        char pair[2];
        core_hex_write(pair, &byte, 1);
        CHECK(t, core_hex_read(&back, (core_str_t){pair, sizeof pair}, 1) && back == byte);
    }
}

static void only_small_digits_are_read(ctest_t *t) {
    for (uint32_t value = 0; value <= UINT8_MAX; value++) {
        const char sign = (char)value;
        const char first[] = {sign, '0'};
        const char second[] = {'0', sign};
        const bool wanted = (sign >= '0' && sign <= '9') || (sign >= 'a' && sign <= 'f');
        unsigned char back = 0;
        CHECK(t, core_hex_read(&back, (core_str_t){first, sizeof first}, 1) == wanted);
        CHECK(t, core_hex_read(&back, (core_str_t){second, sizeof second}, 1) == wanted);
    }
}

static void a_text_of_another_length_is_not_read(ctest_t *t) {
    unsigned char back[2] = {0x5A, 0x5A};
    CHECK(t, !core_hex_read(back, core_str_from_cstr("abc"), 1));
    CHECK(t, !core_hex_read(back, core_str_from_cstr("abc"), 2));
    CHECK(t, !core_hex_read(back, core_str_from_cstr("abcdef"), 2));
    CHECK(t, !core_hex_read(back, core_str_from_cstr(""), 1));
    CHECK(t, back[0] == 0x5A && back[1] == 0x5A);
    CHECK(t, core_hex_read(back, core_str_from_cstr("0fa0"), 2));
    CHECK(t, back[0] == 0x0F && back[1] == 0xA0);
}

static void without_a_text_or_a_place_nothing_is_read(ctest_t *t) {
    unsigned char back = 0x5A;
    CHECK(t, !core_hex_read(&back, (core_str_t){NULL, 2}, 1));
    CHECK(t, !core_hex_read(NULL, core_str_from_cstr("ab"), 1));
    CHECK(t, back == 0x5A);
}

CTEST_SUITE("hex",
    {"the_high_half_stands_first_in_small_letters", the_high_half_stands_first_in_small_letters},
    {"it_writes_twice_the_count_and_no_more", it_writes_twice_the_count_and_no_more},
    {"every_byte_comes_back_from_its_two_digits", every_byte_comes_back_from_its_two_digits},
    {"every_byte_is_read_back_from_its_text", every_byte_is_read_back_from_its_text},
    {"only_small_digits_are_read", only_small_digits_are_read},
    {"a_text_of_another_length_is_not_read", a_text_of_another_length_is_not_read},
    {"without_a_text_or_a_place_nothing_is_read", without_a_text_or_a_place_nothing_is_read})
