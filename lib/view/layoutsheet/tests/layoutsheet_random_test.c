#include "ctest/ctest.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/view/layoutsheet/tests/layoutsheet_kit.h"

enum { WALKS = 2000, STEP_BYTES = 256, SEED = 1587, LEAST_OF_EACH = 1000 };

static void t_what_is_accepted_writes_back_to_the_same_bytes(ctest_t *test) {
    static uint8_t bytes[STEP_BYTES];
    layoutsheet_walked walked = {0};
    simrng_t random;
    uint32_t good = 0;
    simrng_seed(&random, SEED);
    while (good < WALKS) {
        for (size_t index = 0; index < sizeof bytes; index++) bytes[index] = simrng_below(&random, UINT8_MAX + 1u) & UINT8_MAX;
        if (!layoutsheet_kit_walk(bytes, sizeof bytes, &walked)) break;
        good++;
    }
    CHECK_EQ_U64(test, good, WALKS);
    CHECK(test, walked.sheets >= LEAST_OF_EACH);
    CHECK(test, walked.with_gone >= LEAST_OF_EACH);
    CHECK(test, walked.settings >= LEAST_OF_EACH);
    CHECK(test, walked.layouts >= LEAST_OF_EACH);
    CHECK(test, walked.drops >= LEAST_OF_EACH);
    CHECK(test, walked.refused >= LEAST_OF_EACH);
}

CTEST_SUITE("layoutsheet_random", {"what_is_accepted_writes_back_to_the_same_bytes", t_what_is_accepted_writes_back_to_the_same_bytes})
