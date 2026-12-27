#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/access/tests/edgekit.h"
#include "lib/fmt/sha256/sha256.h"

enum { CASES = 2048, WORDS = 4, RECORDED = 1724 };

static const uint64_t recorded[WORDS] = {
    UINT64_C(11820888203116129448), UINT64_C(10136449624969140954), UINT64_C(9328891212226287388), UINT64_C(18132760370441103919)};

static edgekit_case cases[CASES];
static edgekit_outcome outcome;
static uint8_t digest[SHA256_BYTES];
static unsigned char room[SHA256_BYTES + EDGEKIT_EVENT_BYTES];

static bool added(const edgekit_case *item) {
    if (!edgekit_run_case(item, &outcome)) {
        return false;
    }
    memcpy(room, digest, sizeof digest);
    memcpy(room + sizeof digest, edgekit_event(), outcome.len);
    return sha256_of(room, sizeof digest + outcome.len, digest);
}

static size_t all_added(ctest_t *test, size_t count) {
    size_t done = 0;
    for (size_t index = 0; index < count; index++) {
        done += added(&cases[index]) ? 1u : 0u;
    }
    CHECK_EQ_U64(test, done, count);
    return done;
}

static void t_every_recorded_request_gives_the_same_bytes(ctest_t *test) {
    uint64_t words[WORDS] = {0};
    size_t done;
    memset(digest, 0, sizeof digest);
    done = all_added(test, edgekit_token_cases(cases, CASES));
    done += all_added(test, edgekit_request_cases(cases, CASES));
    CHECK_EQ_U64(test, done, RECORDED);
    memcpy(words, digest, sizeof words);
    CHECK_EQ_U64(test, words[0], recorded[0]);
    CHECK_EQ_U64(test, words[1], recorded[1]);
    CHECK_EQ_U64(test, words[2], recorded[2]);
    CHECK_EQ_U64(test, words[3], recorded[3]);
}

CTEST_SUITE("access_record", {"every_recorded_request_gives_the_same_bytes", t_every_recorded_request_gives_the_same_bytes})
