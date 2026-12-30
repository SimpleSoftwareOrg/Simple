#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/nameno/nameno.h"

typedef struct nameno_answer {
    uint8_t digest[SHA256_BYTES];
    bool works;
} nameno_answer;

static nameno_answer nameno_next;

bool sha256_of(const void *bytes, size_t len, uint8_t out[SHA256_BYTES]) {
    if (bytes == NULL || len == 0u || !nameno_next.works) return false;
    memcpy(out, nameno_next.digest, SHA256_BYTES);
    return true;
}

static core_str_t next_digest_starts_with(uint8_t first) {
    memset(nameno_next.digest, 0, 8);
    memset(nameno_next.digest + 8, 0xff, SHA256_BYTES - 8);
    nameno_next.digest[0] = first;
    nameno_next.works = true;
    return core_str_from_cstr("a name");
}

static void t_a_cause_of_0_becomes_1(ctest_t *test) {
    core_str_t name = next_digest_starts_with(0);
    uint64_t number = 7;
    CHECK(test, nameno_as_cause(nameno_of_digest(nameno_next.digest)) == 1u);
    CHECK(test, nameno_cause(name, &number));
    CHECK(test, number == 1u);
    name = next_digest_starts_with(2);
    CHECK(test, nameno_as_cause(nameno_of_digest(nameno_next.digest)) == 2u);
    CHECK(test, nameno_cause(name, &number));
    CHECK(test, number == 2u);
}

static void t_a_check_of_0_is_refused(ctest_t *test) {
    core_str_t name = next_digest_starts_with(0);
    uint64_t number = 7;
    CHECK(test, !nameno_is_check(nameno_of_digest(nameno_next.digest)));
    CHECK(test, !nameno_check(name, &number));
    CHECK(test, number == 0u);
    name = next_digest_starts_with(1);
    CHECK(test, nameno_is_check(nameno_of_digest(nameno_next.digest)));
    CHECK(test, nameno_check(name, &number));
    CHECK(test, number == 1u);
}

static void t_the_plain_number_may_be_0(ctest_t *test) {
    core_str_t name = next_digest_starts_with(0);
    uint64_t number = 7;
    CHECK(test, nameno_of(name, &number));
    CHECK(test, number == 0u);
}

static void t_a_digest_that_fails_gives_no_number(ctest_t *test) {
    core_str_t name = next_digest_starts_with(1);
    uint64_t number = 7;
    nameno_next.works = false;
    CHECK(test, !nameno_of(name, &number));
    CHECK(test, number == 0u);
    number = 7;
    CHECK(test, !nameno_cause(name, &number));
    CHECK(test, number == 0u);
}

CTEST_SUITE("nameno_zero", {"a_cause_of_0_becomes_1", t_a_cause_of_0_becomes_1},
            {"a_check_of_0_is_refused", t_a_check_of_0_is_refused},
            {"the_plain_number_may_be_0", t_the_plain_number_may_be_0},
            {"a_digest_that_fails_gives_no_number", t_a_digest_that_fails_gives_no_number})
