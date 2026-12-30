#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/jutf8/jutf8.h"

static bool jutf8_character_is(const char *text, size_t len, uint32_t expected) {
    const unsigned char *bytes = (const unsigned char *)text;
    return json_utf8_seq_len(bytes, len) == len && json_utf8_character(bytes, len) == expected;
}

static void jutf8_test_first_and_last_of_each_length(ctest_t *test) {
    CHECK(test, jutf8_character_is("\x00", 1, 0) && jutf8_character_is("\x7F", 1, 0x7F));
    CHECK(test, jutf8_character_is("\xC2\x80", 2, 0x80) && jutf8_character_is("\xDF\xBF", 2, 0x7FF));
    CHECK(test, jutf8_character_is("\xE0\xA0\x80", 3, 0x800) && jutf8_character_is("\xEF\xBF\xBF", 3, 0xFFFF));
    CHECK(test, jutf8_character_is("\xF0\x90\x80\x80", 4, 0x10000) && jutf8_character_is("\xF4\x8F\xBF\xBF", 4, 0x10FFFF));
}

static void jutf8_test_letters_in_between(ctest_t *test) {
    CHECK(test, jutf8_character_is("a", 1, 'a'));
    CHECK(test, jutf8_character_is("\xD0\x96", 2, 0x416));
    CHECK(test, jutf8_character_is("\xE2\x82\xAC", 3, 0x20AC));
    CHECK(test, jutf8_character_is("\xF0\x9F\x98\x80", 4, 0x1F600));
}

static void jutf8_test_which_bytes_go_on(ctest_t *test) {
    CHECK(test, json_utf8_continues(0x80) && json_utf8_continues(0xA0) && json_utf8_continues(0xBF));
    CHECK(test, !json_utf8_continues(0) && !json_utf8_continues(0x7F));
    CHECK(test, !json_utf8_continues(0xC0) && !json_utf8_continues(0xFF));
}

CTEST_SUITE("jutf8_character",
            {"first_and_last_of_each_length", jutf8_test_first_and_last_of_each_length},
            {"letters_in_between", jutf8_test_letters_in_between},
            {"which_bytes_go_on", jutf8_test_which_bytes_go_on})
