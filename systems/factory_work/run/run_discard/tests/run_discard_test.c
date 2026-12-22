#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_discard/tests/discard_bench.h"

enum { RUN = 1000, OTHER = 2000 };

static const uint64_t last_run = 72057594037927935u;
static const char *const tails[RUN_DISCARD_STEPS] = {"rm-runhooks1000", "rm-cachehooks1000", "rm-briefhooks1000",
                                                     "rm-publishhooks1000"};
static const uint16_t program_bytes[RUN_DISCARD_STEPS] = {6, 8, 8, 10};

static bool asked(uint8_t step) {
    run_wanted fixed = {0};
    if (discard_bench_kinds(RUN_WANTED) != 1u || discard_bench_kinds(RUN_DISCARDED) != 0u) return false;
    if (!discard_bench_wanted(tails[step], (strlen(tails[step]) + 1u) & UINT32_MAX, &fixed)) return false;
    if (fixed.run_id != discard_bench_step(RUN, step) || fixed.task_id != RUN) return false;
    if (fixed.wall_limit_ms != RUN_DISCARD_WALL_MS || fixed.stream_mask != RUN_DISCARD_STREAMS) return false;
    return fixed.program_bytes == program_bytes[step] && fixed.cwd_bytes == 5u && fixed.arg_count == 1u;
}

static bool ended(uint64_t run_id, uint8_t reason) {
    run_discarded done = {.run_id = run_id, .reason = reason};
    if (discard_bench_kinds(RUN_WANTED) != 0u || discard_bench_kinds(RUN_DISCARDED) != 1u) return false;
    return discard_bench_has(RUN_DISCARDED, &done, sizeof done);
}

static bool exits(uint8_t step, int32_t code) {
    return discard_bench_exit(discard_bench_step(RUN, step), code) == EVTEST_OK;
}

static bool is_free(void) {
    return run_discard_free_slot(discard_bench_table()) == 0u;
}

static bool whole_run(void) {
    if (discard_bench_want(RUN) != EVTEST_OK || !asked(0u)) return false;
    for (uint8_t step = 0; step + 1u < RUN_DISCARD_STEPS; step++) {
        if (!exits(step, 0) || !asked((step + 1u) & UINT8_MAX)) return false;
    }
    return exits(RUN_DISCARD_STEPS - 1u, 0) && ended(RUN, 0u) && is_free();
}

static void t_four_steps_then_the_end(ctest_t *test) {
    CHECK(test, discard_bench_open());
    CHECK(test, whole_run());
}

static void t_twice_in_a_row_works(ctest_t *test) {
    CHECK(test, discard_bench_open());
    for (uint32_t round = 0; round < 3u; round++) CHECK(test, whole_run());
    CHECK_EQ_I64(test, discard_bench_refold(), EVTEST_OK);
}

static void t_a_failed_step_stops_nothing(ctest_t *test) {
    CHECK(test, discard_bench_open());
    CHECK_EQ_I64(test, discard_bench_want(RUN), EVTEST_OK);
    CHECK(test, exits(0u, 0));
    CHECK(test, exits(1u, 1) && asked(2u));
    CHECK(test, exits(2u, 0) && asked(3u));
    CHECK(test, exits(3u, 0));
    CHECK(test, ended(RUN, RUN_WHY_EXIT));
}

static void t_the_first_reason_is_kept(ctest_t *test) {
    CHECK(test, discard_bench_open());
    CHECK_EQ_I64(test, discard_bench_want(RUN), EVTEST_OK);
    CHECK(test, exits(0u, 0));
    CHECK_EQ_I64(test, discard_bench_end(RUN_PROC_KILLED, discard_bench_step(RUN, 1u)), EVTEST_OK);
    CHECK(test, exits(2u, 1));
    CHECK(test, exits(3u, 0));
    CHECK(test, ended(RUN, RUN_WHY_ENDED));
    CHECK_EQ_I64(test, discard_bench_refold(), EVTEST_OK);
}

static void t_every_driver_ending_goes_on(ctest_t *test) {
    static const uint16_t kinds[] = {RUN_PROC_KILLED, RUN_PROC_TIMED_OUT, RUN_PROC_UNKNOWN, RUN_PROC_START_REFUSED};
    for (uint32_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        uint8_t why = kinds[index] == RUN_PROC_START_REFUSED ? RUN_WHY_REFUSED : RUN_WHY_ENDED;
        CHECK(test, discard_bench_open());
        CHECK_EQ_I64(test, discard_bench_want(RUN), EVTEST_OK);
        CHECK_EQ_I64(test, discard_bench_end(kinds[index], discard_bench_step(RUN, 0u)), EVTEST_OK);
        CHECK(test, asked(1u));
        CHECK(test, exits(1u, 0) && exits(2u, 0) && exits(3u, 0));
        CHECK(test, ended(RUN, why));
    }
}

static void t_a_restart_goes_on_with_the_next_step(ctest_t *test) {
    CHECK(test, discard_bench_open());
    CHECK_EQ_I64(test, discard_bench_want(RUN), EVTEST_OK);
    CHECK(test, exits(0u, 0) && exits(1u, 0));
    CHECK_EQ_I64(test, discard_bench_restart(), EVTEST_OK);
    CHECK(test, asked(3u));
    CHECK(test, exits(3u, 0));
    CHECK(test, ended(RUN, RUN_WHY_ENDED));
    CHECK(test, is_free());
}

static void t_a_full_run_table_ends_it(ctest_t *test) {
    run_discarded done = {.run_id = RUN, .reason = RUN_WHY_REFUSED};
    CHECK(test, discard_bench_open());
    CHECK_EQ_I64(test, discard_bench_crowd(), EVTEST_OK);
    CHECK_EQ_I64(test, discard_bench_want(RUN), EVTEST_OK);
    CHECK_EQ_U64(test, discard_bench_kinds(RUN_REFUSED), 1u);
    CHECK(test, discard_bench_has(RUN_DISCARDED, &done, sizeof done));
    CHECK(test, is_free());
    CHECK_EQ_I64(test, discard_bench_refold(), EVTEST_OK);
}

static void t_a_second_ask_is_refused(ctest_t *test) {
    CHECK(test, discard_bench_open());
    CHECK_EQ_I64(test, discard_bench_want(RUN), EVTEST_OK);
    CHECK_EQ_I64(test, discard_bench_want(RUN), EVTEST_OK);
    CHECK(test, ended(RUN, RUN_WHY_TAKEN));
    CHECK(test, exits(0u, 0) && asked(1u));
}

static void t_a_fifth_run_is_refused(ctest_t *test) {
    CHECK(test, discard_bench_open());
    for (uint64_t run_id = OTHER; run_id < OTHER + RUN_DISCARD_SLOTS; run_id++) {
        CHECK_EQ_I64(test, discard_bench_want(run_id), EVTEST_OK);
        CHECK_EQ_U64(test, discard_bench_kinds(RUN_WANTED), 1u);
    }
    CHECK_EQ_I64(test, discard_bench_want(RUN), EVTEST_OK);
    CHECK(test, ended(RUN, RUN_WHY_FULL));
}

static bool refused(uint64_t run_id) {
    return discard_bench_want(run_id) == EVTEST_OK && ended(run_id, RUN_WHY_BAD) && is_free();
}

static void t_only_run_ids_are_taken(ctest_t *test) {
    CHECK(test, discard_bench_open());
    CHECK(test, refused(0u));
    CHECK(test, refused(last_run + 1u));
    CHECK(test, refused(steps_id(RUN, STEPS_DISCARD_FIRST)));
    CHECK_EQ_I64(test, discard_bench_want(last_run), EVTEST_OK);
    CHECK_EQ_U64(test, discard_bench_kinds(RUN_WANTED), 1u);
}

static void t_other_ids_are_ignored(ctest_t *test) {
    CHECK(test, discard_bench_open());
    CHECK_EQ_I64(test, discard_bench_want(RUN), EVTEST_OK);
    CHECK_EQ_I64(test, discard_bench_exit(RUN, 0), EVTEST_OK);
    CHECK_EQ_U64(test, discard_bench_kinds(RUN_WANTED), 0u);
    CHECK(test, exits(1u, 0));
    CHECK_EQ_U64(test, discard_bench_kinds(RUN_WANTED), 0u);
    CHECK_EQ_I64(test, discard_bench_exit(steps_id(RUN, STEPS_HARVEST), 0), EVTEST_OK);
    CHECK_EQ_U64(test, discard_bench_kinds(RUN_WANTED), 0u);
    CHECK(test, exits(0u, 0) && asked(1u));
}

CTEST_SUITE("run_discard",
            {"four_steps_then_the_end", t_four_steps_then_the_end},
            {"twice_in_a_row_works", t_twice_in_a_row_works},
            {"a_failed_step_stops_nothing", t_a_failed_step_stops_nothing},
            {"the_first_reason_is_kept", t_the_first_reason_is_kept},
            {"every_driver_ending_goes_on", t_every_driver_ending_goes_on},
            {"a_restart_goes_on_with_the_next_step", t_a_restart_goes_on_with_the_next_step},
            {"a_full_run_table_ends_it", t_a_full_run_table_ends_it},
            {"a_second_ask_is_refused", t_a_second_ask_is_refused},
            {"a_fifth_run_is_refused", t_a_fifth_run_is_refused},
            {"only_run_ids_are_taken", t_only_run_ids_are_taken},
            {"other_ids_are_ignored", t_other_ids_are_ignored})
