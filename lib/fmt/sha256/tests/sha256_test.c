#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

static const uint8_t empty_digest[SHA256_BYTES] = {
    0xe3, 0xb0, 0xc4, 0x42, 0x98, 0xfc, 0x1c, 0x14, 0x9a, 0xfb, 0xf4, 0xc8, 0x99, 0x6f, 0xb9, 0x24,
    0x27, 0xae, 0x41, 0xe4, 0x64, 0x9b, 0x93, 0x4c, 0xa4, 0x95, 0x99, 0x1b, 0x78, 0x52, 0xb8, 0x55};

static const uint8_t abc_digest[SHA256_BYTES] = {
    0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
    0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad};

static void t_the_digests_of_fips_180_examples(ctest_t *test) {
    uint8_t digest[SHA256_BYTES];
    CHECK(test, sha256_of(NULL, 0, digest));
    CHECK(test, memcmp(digest, empty_digest, sizeof digest) == 0);
    CHECK(test, sha256_of("abc", 3, digest));
    CHECK(test, memcmp(digest, abc_digest, sizeof digest) == 0);
}

static void t_one_changed_byte_changes_the_digest(ctest_t *test) {
    static uint8_t text[65536];
    uint8_t first[SHA256_BYTES];
    uint8_t second[SHA256_BYTES];
    memset(text, 'a', sizeof text);
    CHECK(test, sha256_of(text, sizeof text, first));
    text[sizeof text - 1u] = 'b';
    CHECK(test, sha256_of(text, sizeof text, second));
    CHECK(test, memcmp(first, second, sizeof first) != 0);
}

static void t_null_arguments_are_refused(ctest_t *test) {
    uint8_t digest[SHA256_BYTES];
    CHECK(test, !sha256_of(NULL, 1, digest));
    CHECK(test, !sha256_of("abc", 3, NULL));
}

CTEST_SUITE("sha256",
            {"the_digests_of_fips_180_examples", t_the_digests_of_fips_180_examples},
            {"one_changed_byte_changes_the_digest", t_one_changed_byte_changes_the_digest},
            {"null_arguments_are_refused", t_null_arguments_are_refused})
