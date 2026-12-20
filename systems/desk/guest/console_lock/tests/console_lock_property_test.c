#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/console_lock/tests/console_lock_bench.h"

static uint64_t prop_next(uint64_t *seed) {
    uint64_t value = *seed + UINT64_C(0x9E3779B97F4A7C15);
    *seed = value;
    value = (value ^ (value >> 30u)) * UINT64_C(0xBF58476D1CE4E5B9);
    value = (value ^ (value >> 27u)) * UINT64_C(0x94D049BB133111EB);
    return value ^ (value >> 31u);
}

static void prop_step(uint64_t *seed, uint32_t step_num) {
    uint64_t draw = prop_next(seed);
    uint64_t action = draw % 10u;
    if (action < 4u) {
        uint8_t status = (uint8_t)((draw >> 8u) % 4u);
        (void)clk_bench_probe((int64_t)step_num * 100, status);
    } else if (action < 7u) {
        uint32_t missed = (uint32_t)((draw >> 16u) % 5u);
        (void)clk_bench_tick(missed);
    } else if (action < 9u) {
        const console_lock_state *state = clk_bench_state();
        uint64_t check_id = ((draw >> 24u) & 1u) != 0u ? state->active_check_id : (draw >> 32u);
        uint16_t site_id = ((draw >> 25u) & 1u) != 0u ? state->active_site_id : (uint16_t)((draw >> 40u) % 4u);
        uint8_t passed = (uint8_t)((draw >> 26u) % 3u);
        (void)clk_bench_landmark_checked(check_id, site_id, passed);
    } else {
        uint16_t site_id = (uint16_t)((draw >> 16u) % 3u);
        (void)clk_bench_landmark_set(site_id, (uint32_t)(step_num + 1u), (uint8_t)(draw & 0xFFu));
    }
}

static console_lock_state prop_saved;

static void prop_run_sequence(ctest_t *test, uint64_t initial_seed) {
    uint64_t seed = initial_seed;
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_settings(5u, 2u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_landmark_set(1u, 100u, 0x22u), EVTEST_OK);
    for (uint32_t step = 1; step <= 200u; step++) {
        uint8_t probe_before = clk_bench_state()->last_probe;
        uint8_t timed_out_before = clk_bench_state()->probe_timed_out;
        prop_step(&seed, step);
        if (clk_bench_has_output_kind(GUEST_CONSOLE_UNLOCKED)) {
            CHECK_EQ_U64(test, probe_before, GUEST_CONSOLE_PROBE_FREE);
            CHECK_EQ_U64(test, timed_out_before, 0);
            CHECK(test, console_lock_work_allowed(clk_bench_state()));
        }
    }
    memcpy(&prop_saved, clk_bench_state(), sizeof prop_saved);
    CHECK_EQ_I64(test, evtest_kit_refold(clk_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, &prop_saved, sizeof prop_saved, clk_bench_state(), sizeof prop_saved);
}

static void t_never_unlocks_while_probe_held_or_unknown(ctest_t *test) {
    prop_run_sequence(test, UINT64_C(0x123456789ABCDEF0));
    prop_run_sequence(test, UINT64_C(0x0FEDCBA987654321));
    prop_run_sequence(test, UINT64_C(0xCAFEBABE01020304));
}

CTEST_SUITE("console_lock_property",
            {"never_unlocks_while_probe_held_or_unknown", t_never_unlocks_while_probe_held_or_unknown})
