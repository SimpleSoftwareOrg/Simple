#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_disk/tests/disk_bench.h"

static const uint16_t all_endings[] = {
    RUN_PROC_EXITED,
    RUN_PROC_KILLED,
    RUN_PROC_TIMED_OUT,
    RUN_PROC_UNKNOWN,
    RUN_PROC_START_REFUSED,
    RUN_REFUSED,
    RUN_LOST
};

static void check_done(ctest_t *test) {
    CHECK_EQ_U64(test, disk_bench_odd(), 0u);
    CHECK_EQ_I64(test, disk_bench_refold(), EVTEST_OK);
}

static uint64_t start_one_look(ctest_t *test, uint32_t at_s) {
    CHECK_EQ_I64(test, disk_bench_tick(0u, at_s), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_WANTED), 1u);
    return disk_bench_step_id();
}

static void t_watch_off_mid_look_takes_each_ending(ctest_t *test) {
    for (uint32_t idx = 0u; idx < sizeof all_endings / sizeof all_endings[0]; idx++) {
        uint64_t step_id;
        CHECK(test, disk_bench_open());
        CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
        step_id = start_one_look(test, 1u);
        CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_NO_PROGRAM), EVTEST_OK);
        CHECK_EQ_U64(test, disk_bench_state()->look.step_run, steps_run(step_id));
        CHECK_EQ_I64(test, disk_bench_end(all_endings[idx], step_id), EVTEST_OK);
        CHECK_EQ_U64(test, disk_bench_state()->look.step_run, 0u);
        CHECK_EQ_I64(test, disk_bench_tick(3599u, 3601u), EVTEST_OK);
        CHECK_EQ_U64(test, disk_bench_kinds(RUN_WANTED), 0u);
        check_done(test);
    }
}

static void other_runs(ctest_t *test, uint32_t count) {
    for (uint32_t idx = 0u; idx < count; idx++) {
        CHECK_EQ_I64(test, disk_bench_other_run(steps_id((uint64_t)idx + 1u, STEPS_PULL)), EVTEST_OK);
    }
}

static void t_restart_mid_look_waits_for_its_loss(ctest_t *test) {
    uint32_t at_s = 2u;
    CHECK(test, disk_bench_open());
    other_runs(test, 6u);
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    (void)start_one_look(test, 1u);
    CHECK_EQ_I64(test, disk_bench_restart(), EVTEST_OK);
    for (; disk_bench_state()->look.step_run != 0u && at_s < 6u; at_s++) {
        CHECK_EQ_I64(test, disk_bench_tick(0u, at_s), EVTEST_OK);
        CHECK_EQ_U64(test, disk_bench_kinds(RUN_WANTED), 0u);
    }
    CHECK(test, at_s > 2u);
    CHECK_EQ_U64(test, disk_bench_state()->look.step_run, 0u);
    CHECK_EQ_U64(test, disk_bench_state()->look.failures, 1u);
    CHECK_EQ_I64(test, disk_bench_tick(57u, at_s + 57u), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_WANTED), 0u);
    check_done(test);
}

static void t_restart_mid_look_into_an_off_watch(ctest_t *test) {
    for (uint32_t idx = 0u; idx < sizeof all_endings / sizeof all_endings[0]; idx++) {
        uint64_t step_id;
        CHECK(test, disk_bench_open());
        CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
        step_id = start_one_look(test, 1u);
        other_runs(test, 6u);
        CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_NO_PROGRAM), EVTEST_OK);
        CHECK_EQ_I64(test, disk_bench_restart(), EVTEST_OK);
        CHECK_EQ_I64(test, disk_bench_end(all_endings[idx], step_id), EVTEST_OK);
        CHECK_EQ_U64(test, disk_bench_state()->look.step_run, 0u);
        CHECK_EQ_U64(test, run_disk_need(disk_bench_state()).seconds, 0u);
        CHECK_EQ_I64(test, disk_bench_tick(3599u, 3601u), EVTEST_OK);
        CHECK_EQ_U64(test, disk_bench_kinds(RUN_WANTED), 0u);
        check_done(test);
    }
}

static void t_restart_between_looks_asks_on_the_next_tick(ctest_t *test) {
    uint64_t step_id;
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    step_id = start_one_look(test, 1u);
    CHECK_EQ_I64(test, disk_bench_end(RUN_PROC_KILLED, step_id), EVTEST_OK);
    CHECK_EQ_I64(test, disk_bench_restart(), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_WANTED), 0u);
    (void)start_one_look(test, 2u);
    check_done(test);
}

static void check_fail_wait(ctest_t *test, uint32_t wait_s, uint32_t *clock_s) {
    uint64_t step_id = start_one_look(test, *clock_s);
    CHECK_EQ_I64(test, disk_bench_end(RUN_PROC_KILLED, step_id), EVTEST_OK);
    (*clock_s)++;
    CHECK_EQ_I64(test, disk_bench_tick(0u, *clock_s), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_WANTED), 0u);
    *clock_s += wait_s - 1u;
    CHECK_EQ_I64(test, disk_bench_tick(wait_s - 2u, *clock_s), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_WANTED), 0u);
    (*clock_s)++;
}

static void t_every_bad_ending_is_a_failure(ctest_t *test) {
    for (uint32_t idx = 0u; idx < sizeof all_endings / sizeof all_endings[0]; idx++) {
        CHECK(test, disk_bench_open());
        CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
        CHECK_EQ_I64(test, disk_bench_end(all_endings[idx], start_one_look(test, 1u)), EVTEST_OK);
        CHECK_EQ_U64(test, disk_bench_state()->look.failures, 1u);
        CHECK_EQ_I64(test, disk_bench_tick(0u, 2u), EVTEST_OK);
        CHECK_EQ_U64(test, disk_bench_kinds(RUN_WANTED), 0u);
        check_done(test);
    }
}

static void t_failure_waits_back_off_and_reset(ctest_t *test) {
    static const uint32_t waits[] = {60u, 120u, 240u, 480u, 960u, 1800u, 1800u};
    uint32_t clock_s = 1u;
    uint64_t step_id;
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    for (uint32_t idx = 0u; idx < sizeof waits / sizeof waits[0]; idx++) {
        check_fail_wait(test, waits[idx], &clock_s);
    }
    step_id = start_one_look(test, clock_s);
    CHECK_EQ_I64(test, disk_bench_exit(step_id, 0, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_state()->look.failures, 0u);
    CHECK_EQ_I64(test, disk_bench_tick(0u, clock_s + 1u), EVTEST_OK);
    CHECK_EQ_I64(test, disk_bench_tick(58u, clock_s + 60u), EVTEST_OK);
    CHECK_EQ_U64(test, disk_bench_kinds(RUN_WANTED), 0u);
    clock_s += 61u;
    check_fail_wait(test, 60u, &clock_s);
    check_done(test);
}

static uint32_t looks_within(ctest_t *test, uint32_t seconds) {
    uint32_t at_s = 0u;
    uint32_t looks = 0u;
    while (at_s < seconds && looks <= seconds / 60u + 9u) {
        uint32_t need_s = run_disk_need(disk_bench_state()).seconds;
        CHECK(test, need_s > 0u);
        at_s += need_s;
        CHECK_EQ_I64(test, disk_bench_tick(need_s - 1u, at_s), EVTEST_OK);
        if (disk_bench_kinds(RUN_WANTED) == 0u) continue;
        looks++;
        CHECK_EQ_I64(test, disk_bench_exit(disk_bench_step_id(), 0, 0u), EVTEST_OK);
    }
    return looks;
}

static void t_a_program_that_always_ends_at_once_is_not_started_every_second(ctest_t *test) {
    uint32_t looks;
    CHECK(test, disk_bench_open());
    CHECK_EQ_I64(test, disk_bench_watch(RUN_DISK_WATCH_ON), EVTEST_OK);
    looks = looks_within(test, 3600u);
    CHECK(test, looks <= 69u);
    CHECK(test, looks >= 25u);
    check_done(test);
}

CTEST_SUITE("run_disk_end",
            {"watch_off_mid_look_takes_each_ending", t_watch_off_mid_look_takes_each_ending},
            {"restart_mid_look_waits_for_its_loss", t_restart_mid_look_waits_for_its_loss},
            {"restart_mid_look_into_an_off_watch", t_restart_mid_look_into_an_off_watch},
            {"restart_between_looks_asks_on_the_next_tick", t_restart_between_looks_asks_on_the_next_tick},
            {"a_program_that_always_ends_at_once_is_not_started_every_second",
             t_a_program_that_always_ends_at_once_is_not_started_every_second},
            {"every_bad_ending_is_a_failure", t_every_bad_ending_is_a_failure},
            {"failure_waits_back_off_and_reset", t_failure_waits_back_off_and_reset})
