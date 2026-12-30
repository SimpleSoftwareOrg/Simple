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

static const char two_blocks[] = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";

static const uint8_t two_blocks_digest[SHA256_BYTES] = {
    0x24, 0x8d, 0x6a, 0x61, 0xd2, 0x06, 0x38, 0xb8, 0xe5, 0xc0, 0x26, 0x93, 0x0c, 0x3e, 0x60, 0x39,
    0xa3, 0x3c, 0xe4, 0x59, 0x64, 0xff, 0x21, 0x67, 0xf6, 0xec, 0xed, 0xd4, 0x19, 0xdb, 0x06, 0xc1};

static const uint8_t million_digest[SHA256_BYTES] = {
    0xcd, 0xc7, 0x6e, 0x5c, 0x99, 0x14, 0xfb, 0x92, 0x81, 0xa1, 0xc7, 0xe2, 0x84, 0xd7, 0x3e, 0x67,
    0xf1, 0x80, 0x9a, 0x48, 0xa4, 0x97, 0x20, 0x0e, 0x04, 0x6d, 0x39, 0xcc, 0xc7, 0x11, 0x2c, 0xd0};

static void t_the_long_nist_examples(ctest_t *test) {
    static uint8_t million[1000000];
    uint8_t digest[SHA256_BYTES];
    CHECK(test, sha256_of(two_blocks, sizeof two_blocks - 1u, digest));
    CHECK(test, memcmp(digest, two_blocks_digest, sizeof digest) == 0);
    memset(million, 'a', sizeof million);
    CHECK(test, sha256_of(million, sizeof million, digest));
    CHECK(test, memcmp(digest, million_digest, sizeof digest) == 0);
}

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

static void t_a_digest_that_must_be_made_is_the_same_or_the_program_ends(ctest_t *test) {
    uint8_t digest[SHA256_BYTES];
    sha256_must("abc", 3, digest);
    CHECK_EQ_MEM(test, digest, sizeof digest, abc_digest, sizeof abc_digest);
    sha256_must(NULL, 0, digest);
    CHECK_EQ_MEM(test, digest, sizeof digest, empty_digest, sizeof empty_digest);
    CHECK_TRAPS(test, sha256_must(NULL, 3, digest));
    CHECK_TRAPS(test, sha256_must("abc", 3, NULL));
}

static void t_null_arguments_are_refused(ctest_t *test) {
    uint8_t digest[SHA256_BYTES];
    CHECK(test, !sha256_of(NULL, 1, digest));
    CHECK(test, !sha256_of("abc", 3, NULL));
}

CTEST_SUITE("sha256",
            {"the_digests_of_fips_180_examples", t_the_digests_of_fips_180_examples},
            {"the_long_nist_examples", t_the_long_nist_examples},
            {"one_changed_byte_changes_the_digest", t_one_changed_byte_changes_the_digest},
            {"a_digest_that_must_be_made_is_the_same_or_the_program_ends", t_a_digest_that_must_be_made_is_the_same_or_the_program_ends},
            {"null_arguments_are_refused", t_null_arguments_are_refused})
