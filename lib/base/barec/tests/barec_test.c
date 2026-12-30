#define _GNU_SOURCE
#include <string.h>
#include <strings.h>

#include "ctest/ctest.h"

enum { TEXT_BYTES = 12 };

static const char *volatile text = "abc\0def\xff";

static void t_the_length_ends_at_the_first_zero(ctest_t *test) {
    CHECK_EQ_U64(test, strlen(text), 3);
    CHECK_EQ_U64(test, strlen(text + 3), 0);
    CHECK_EQ_U64(test, strlen(text + 4), 4);
}

static void t_a_difference_at_any_place_is_seen(ctest_t *test) {
    unsigned char copy[TEXT_BYTES] = "abc\0def\xff";
    CHECK_EQ_I64(test, bcmp(text, copy, 9), 0);
    for (size_t place = 0; place < 9; place++) {
        copy[place] ^= 0x80u;
        CHECK(test, bcmp(text, copy, 9) != 0);
        CHECK_EQ_I64(test, bcmp(text, copy, place), 0);
        copy[place] ^= 0x80u;
    }
}

static void t_a_byte_is_found_at_its_first_place_or_not_at_all(ctest_t *test) {
    CHECK(test, memchr(text, 'd', 9) == text + 4);
    CHECK(test, memchr(text, 0, 9) == text + 3);
    CHECK(test, memchr(text, -1, 9) == text + 7);
    CHECK(test, memchr(text, 'd', 4) == NULL);
}

static void t_a_wipe_leaves_zeros_and_ends_where_it_should(ctest_t *test) {
    unsigned char bytes[TEXT_BYTES] = "abcdefghijk";
    static const unsigned char wanted[TEXT_BYTES] = "\0\0\0\0\0fghijk";
    explicit_bzero(bytes, 5);
    CHECK_EQ_MEM(test, bytes, sizeof bytes, wanted, sizeof wanted);
}

CTEST_SUITE("barec",
            {"the_length_ends_at_the_first_zero", t_the_length_ends_at_the_first_zero},
            {"a_difference_at_any_place_is_seen", t_a_difference_at_any_place_is_seen},
            {"a_byte_is_found_at_its_first_place_or_not_at_all", t_a_byte_is_found_at_its_first_place_or_not_at_all},
            {"a_wipe_leaves_zeros_and_ends_where_it_should", t_a_wipe_leaves_zeros_and_ends_where_it_should})
