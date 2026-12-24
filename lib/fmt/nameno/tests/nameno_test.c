#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/nameno/nameno.h"

enum { NAMES = 3, GUARD_BYTES = 4, GUARD = '#' };

typedef struct nameno_row {
    const char *name;
    const char *hex;
    uint8_t digest[SHA256_BYTES];
    uint64_t number;
} nameno_row;

static const nameno_row nameno_rows[NAMES] = {
    {"abc",
     "ba7816bf8f01cfea",
     {0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
      0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad},
     UINT64_C(0xeacf018fbf1678ba)},
    {"simple:lib/ds/checkrule:rule_test",
     "1b64c2597f61a408",
     {0x1b, 0x64, 0xc2, 0x59, 0x7f, 0x61, 0xa4, 0x08, 0xaa, 0xab, 0x27, 0x31, 0xce, 0x6c, 0x06, 0x46,
      0xf6, 0x47, 0xd5, 0xc0, 0x29, 0x48, 0x4e, 0x68, 0x8e, 0x7c, 0xa0, 0x2f, 0xeb, 0x6c, 0x73, 0x1c},
     UINT64_C(0x08a4617f59c2641b)},
    {"alarm\nd\xc3\xa9p\xc3\xb4t",
     "d2785048c43a48a9",
     {0xd2, 0x78, 0x50, 0x48, 0xc4, 0x3a, 0x48, 0xa9, 0xbd, 0xb5, 0xf4, 0xdf, 0x18, 0xaa, 0xc2, 0x5c,
      0x03, 0xdf, 0x2c, 0x19, 0x2e, 0xae, 0x94, 0x05, 0xb2, 0xd5, 0x23, 0xee, 0xe5, 0x20, 0x6b, 0x17},
     UINT64_C(0xa9483ac4485078d2)}};

static void check_number(ctest_t *test, const nameno_row *row) {
    core_str_t name = core_str_from_cstr(row->name);
    uint64_t number = 0;
    CHECK(test, nameno_of_digest(row->digest) == row->number);
    CHECK(test, nameno_of(name, &number));
    CHECK(test, number == row->number);
    number = 0;
    CHECK(test, nameno_cause(name, &number));
    CHECK(test, number == row->number);
    number = 0;
    CHECK(test, nameno_check(name, &number));
    CHECK(test, number == row->number);
}

static void t_the_smallest_byte_comes_first(ctest_t *test) {
    for (size_t place = 0; place < NAMES; place++) check_number(test, &nameno_rows[place]);
}

static void check_hex(ctest_t *test, uint64_t number, const char *hex) {
    char text[NAMENO_HEX_DIGITS + GUARD_BYTES];
    memset(text, GUARD, sizeof text);
    nameno_hex(number, text);
    CHECK(test, memcmp(text, hex, NAMENO_HEX_DIGITS) == 0);
    for (size_t place = NAMENO_HEX_DIGITS; place < sizeof text; place++) CHECK(test, text[place] == GUARD);
}

static void t_hex_is_the_start_of_the_digest(ctest_t *test) {
    for (size_t place = 0; place < NAMES; place++) {
        check_hex(test, nameno_of_digest(nameno_rows[place].digest), nameno_rows[place].hex);
    }
    check_hex(test, 0, "0000000000000000");
    check_hex(test, 1, "0100000000000000");
}

static void t_only_the_first_8_bytes_count(ctest_t *test) {
    uint8_t digest[SHA256_BYTES] = {0};
    memset(digest + 8, 0xff, sizeof digest - 8u);
    CHECK(test, nameno_of_digest(digest) == 0u);
    digest[7] = 0x80;
    CHECK(test, nameno_of_digest(digest) == UINT64_C(0x8000000000000000));
}

static void t_a_name_ends_at_its_length(ctest_t *test) {
    core_str_t part = {"abcd", 3};
    core_str_t with_zero = {"abc", 4};
    uint64_t number = 0;
    CHECK(test, nameno_of(part, &number));
    CHECK(test, number == nameno_rows[0].number);
    CHECK(test, nameno_of(with_zero, &number));
    CHECK(test, number != nameno_rows[0].number);
}

static void check_refused(ctest_t *test, core_str_t name) {
    uint64_t number = 7;
    CHECK(test, !nameno_of(name, &number));
    CHECK(test, number == 0u);
    number = 7;
    CHECK(test, !nameno_cause(name, &number));
    CHECK(test, number == 0u);
    number = 7;
    CHECK(test, !nameno_check(name, &number));
    CHECK(test, number == 0u);
}

static void t_an_empty_name_is_refused(ctest_t *test) {
    check_refused(test, (core_str_t){"abc", 0});
    check_refused(test, (core_str_t){NULL, 0});
}

static void t_missing_arguments_are_refused(ctest_t *test) {
    core_str_t name = core_str_from_cstr("abc");
    check_refused(test, (core_str_t){NULL, 3});
    CHECK(test, !nameno_of(name, NULL));
    CHECK(test, !nameno_cause(name, NULL));
    CHECK(test, !nameno_check(name, NULL));
}

CTEST_SUITE("nameno", {"the_smallest_byte_comes_first", t_the_smallest_byte_comes_first},
            {"hex_is_the_start_of_the_digest", t_hex_is_the_start_of_the_digest},
            {"only_the_first_8_bytes_count", t_only_the_first_8_bytes_count},
            {"a_name_ends_at_its_length", t_a_name_ends_at_its_length},
            {"an_empty_name_is_refused", t_an_empty_name_is_refused},
            {"missing_arguments_are_refused", t_missing_arguments_are_refused})
