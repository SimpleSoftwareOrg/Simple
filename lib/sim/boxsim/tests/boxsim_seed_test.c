#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/boxsim/tests/boxkit.h"
#include "lib/sim/simrng/simrng.h"

enum { SEEDS = 100, NAMES = 12, END_MS = 60000, STRIDE_MS = 97, START_SPAN_MS = 900, WALL_SPAN_MS = 9000 };

static boxkit jumped;
static boxkit strode;

static boxsim_script any_script(simrng_t *random) {
    boxsim_script script = {0};
    script.step_count = (uint32_t)simrng_below(random, BOXSIM_STEPS + 1u);
    script.start_ms = (uint32_t)simrng_below(random, START_SPAN_MS);
    script.endless = simrng_below(random, 8) == 0;
    script.digest = simrng_u64(random);
    for (uint32_t index = 0; index < script.step_count; index++) {
        boxsim_step *step = &script.steps[index];
        step->work[BOXSIM_CPU] = simrng_below(random, 3000);
        step->most[BOXSIM_CPU] = 1u + (uint32_t)simrng_below(random, 4000);
        step->work[BOXSIM_DISK_OPS] = simrng_below(random, 9000);
        step->most[BOXSIM_DISK_OPS] = 1u + (uint32_t)simrng_below(random, 15000);
        step->work[BOXSIM_NETWORK] = simrng_below(random, 30000000);
        step->most[BOXSIM_NETWORK] = 1000u + (uint32_t)simrng_below(random, 60000000);
        step->memory_bytes = simrng_below(random, BOXKIT_ROOMY + BOXKIT_ROOMY / 8);
    }
    return script;
}

static bool fill(boxkit *kit, uint64_t seed) {
    simrng_t random;
    bool good = boxkit_open(kit, &machinesim_profiles[0]);
    simrng_seed(&random, seed);
    for (uint64_t name = 1; name <= NAMES; name++) {
        const boxsim_script script = any_script(&random);
        const boxsim_limits limits = {BOXKIT_ROOMY, BOXKIT_ROOMY, 1u + simrng_below(&random, WALL_SPAN_MS)};
        good = good && boxsim_start(&kit->boxes, name, &limits, &script) == BOXSIM_OK;
    }
    return good;
}

static void t_small_and_large_strides_end_the_same_way(ctest_t *test) {
    for (uint64_t seed = 0; seed < SEEDS; seed++) {
        CHECK(test, fill(&jumped, seed));
        CHECK(test, fill(&strode, seed));
        boxkit_run_to(&jumped, END_MS);
        for (uint64_t at_ms = 0; at_ms < END_MS; at_ms += STRIDE_MS) {
            boxsim_advance(&strode.boxes, at_ms);
        }
        CHECK_EQ_U64(test, boxkit_count(&jumped, 1), NAMES);
        CHECK_EQ_U64(test, boxkit_count(&jumped, 0), NAMES);
        CHECK_EQ_MEM(test, jumped.seen, sizeof jumped.seen, strode.seen, sizeof strode.seen);
    }
}

CTEST_SUITE("boxsim_seed", {"small_and_large_strides_end_the_same_way", t_small_and_large_strides_end_the_same_way})
