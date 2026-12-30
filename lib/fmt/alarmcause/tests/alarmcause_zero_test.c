#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/alarmcause/alarmcause.h"

typedef struct alarmcause_fake_digest {
    uint8_t digest[SHA256_BYTES];
    bool works;
} alarmcause_fake_digest;

static alarmcause_fake_digest alarmcause_zero_next;

bool sha256_of(const void *bytes, size_t len, uint8_t out[SHA256_BYTES]) {
    if (bytes == NULL || len == 0u || !alarmcause_zero_next.works) return false;
    memcpy(out, alarmcause_zero_next.digest, SHA256_BYTES);
    return true;
}

static void set_first_byte(uint8_t first) {
    memset(alarmcause_zero_next.digest, 0, 8u);
    memset(alarmcause_zero_next.digest + 8u, 0xff, SHA256_BYTES - 8u);
    alarmcause_zero_next.digest[0] = first;
    alarmcause_zero_next.works = true;
}

static void a_zero_digest_becomes_one(ctest_t *test) {
    uint64_t key = 7u;
    set_first_byte(0u);
    CHECK(test, alarmcause_key(core_str_from_cstr("errors"), core_str_from_cstr("app web"), &key));
    CHECK_EQ_U64(test, key, 1u);
    set_first_byte(2u);
    CHECK(test, alarmcause_key(core_str_from_cstr("errors"), core_str_from_cstr("app web"), &key));
    CHECK_EQ_U64(test, key, 2u);
}

static void a_failed_digest_gives_no_key(ctest_t *test) {
    uint64_t key = 7u;
    alarmcause_zero_next.works = false;
    CHECK(test, !alarmcause_key(core_str_from_cstr("errors"), core_str_from_cstr("app web"), &key));
    CHECK_EQ_U64(test, key, 0u);
}

CTEST_SUITE(
    "alarmcause_zero",
    {"a_zero_digest_becomes_one", a_zero_digest_becomes_one},
    {"a_failed_digest_gives_no_key", a_failed_digest_gives_no_key})
