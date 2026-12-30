#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/narrow.h"
#include "lib/rt/evhost/tests/beside_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { SEEDS = 400, STEPS = 200, BYTE_VALUES = 256 };

static void t_random_turns_beside_a_working_host_end_as_a_start(ctest_t *test) {
    uint8_t steps[STEPS];
    simrng_t random;
    for (uint64_t seed = 1; seed <= SEEDS; seed++) {
        simrng_seed(&random, seed);
        for (uint32_t index = 0; index < STEPS; index++) CHECK(test, core_narrow_u8(simrng_below(&random, BYTE_VALUES), &steps[index]));
        if (!beside_play(steps, sizeof steps)) CHECK_EQ_U64(test, seed, 0);
        CHECK_EQ_U64(test, beside_apart, 0);
    }
}

CTEST_SUITE("evhost_beside_play", {"random_turns_beside_a_working_host_end_as_a_start", t_random_turns_beside_a_working_host_end_as_a_start})
