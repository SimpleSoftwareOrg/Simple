#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_container/tests/container_bench.h"
#include "systems/factory_work/run/steps/steps.h"

static run_wanted helper_want(uint64_t run_id) {
    run_wanted want = {.run_id = run_keep_helper_id(run_id), .task_id = 3u, .wall_limit_ms = RUN_CONTAINER_KILL_WALL_MS,
                       .arg_count = 1, .program_bytes = 11, .cwd_bytes = 9, .args_bytes = 5, .stream_mask = 3};
    return want;
}

static bool holds_wanted(const run_wanted *want, const char *tail) {
    for (uint32_t index = 0; index < container_bench_count(); index++) {
        if (container_bench_wanted_is(index, want, tail)) return true;
    }
    return false;
}

static bool holds_start(const run_wanted *want, const char *tail) {
    for (uint32_t index = 0; index < container_bench_count(); index++) {
        if (container_bench_start_is(index, want, tail)) return true;
    }
    return false;
}

static bool holds(uint16_t kind, const void *payload, uint32_t len) {
    for (uint32_t index = 0; index < container_bench_count(); index++) {
        if (container_bench_is(index, kind, payload, len)) return true;
    }
    return false;
}

static void t_a_restart_kills_the_container_of_every_open_run(ctest_t *test) {
    run_wanted first = helper_want(1000u);
    run_wanted second = helper_want(1001u);
    CHECK(test, container_bench_open());
    CHECK_EQ_I64(test, container_bench_want(1000u, 3u), EVTEST_OK);
    CHECK_EQ_I64(test, container_bench_answer(RUN_PROC_STARTED, 1000u), EVTEST_OK);
    CHECK_EQ_I64(test, container_bench_want(1001u, 3u), EVTEST_OK);
    CHECK_EQ_I64(test, container_bench_restart(2u), EVTEST_OK);
    CHECK(test, holds_wanted(&first, "docker-killruns/10001000"));
    CHECK(test, holds_wanted(&second, "docker-killruns/10011001"));
    CHECK(test, holds_start(&first, "docker-killruns/10001000"));
    CHECK(test, holds_start(&second, "docker-killruns/10011001"));
    CHECK_EQ_U64(test, container_bench_slot(1000u)->state, RUN_STATE_UNKNOWN);
    CHECK_EQ_U64(test, container_bench_slot(1001u)->state, RUN_STATE_UNKNOWN);
    CHECK_EQ_U64(test, container_bench_slot(first.run_id)->state, RUN_STATE_REQUESTED);
    CHECK_EQ_U64(test, container_bench_slot(second.run_id)->state, RUN_STATE_REQUESTED);
    CHECK_EQ_U64(test, run_keep_helpers(container_bench_table()), 2u);
}

static bool killed_at_restart(uint64_t run_id) {
    run_slot const *slot = container_bench_slot(run_keep_helper_id(run_id));
    return slot != NULL && slot->state == RUN_STATE_REQUESTED;
}

static void t_a_restart_never_kills_a_harvest_a_scan_or_a_foreign_name(ctest_t *test) {
    const uint64_t others[] = {steps_id(1000u, STEPS_HARVEST), steps_id(1000u, STEPS_SCAN), steps_id(1000u, STEPS_PULL),
                               steps_id(1000u, STEPS_CLONE_FIRST), steps_id(1000u, STEPS_HARVEST_AGAIN)};
    CHECK(test, container_bench_open());
    CHECK_EQ_I64(test, container_bench_want(1000u, 3u), EVTEST_OK);
    for (uint32_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK_EQ_I64(test, container_bench_want(others[index], 3u), EVTEST_OK);
    }
    CHECK_EQ_I64(test, container_bench_restart(2u), EVTEST_OK);
    CHECK(test, killed_at_restart(1000u));
    for (uint32_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        CHECK(test, !killed_at_restart(others[index]));
    }
    CHECK_EQ_U64(test, run_keep_helpers(container_bench_table()), 1u);
}

static void t_a_restart_with_no_open_run_sends_nothing(ctest_t *test) {
    CHECK(test, container_bench_open());
    CHECK_EQ_I64(test, container_bench_want(1000u, 3u), EVTEST_OK);
    CHECK_EQ_I64(test, container_bench_answer(RUN_PROC_EXITED, 1000u), EVTEST_OK);
    CHECK_EQ_I64(test, container_bench_restart(2u), EVTEST_OK);
    CHECK_EQ_U64(test, container_bench_count(), 0u);
}

static void t_a_restart_during_a_stop_refuses_the_second_helper(ctest_t *test) {
    run_refused refused = {.run_id = run_keep_helper_id(1000u), .task_id = 3u, .reason = RUN_REFUSED_DUPLICATE};
    CHECK(test, container_bench_open());
    CHECK_EQ_I64(test, container_bench_want(1000u, 3u), EVTEST_OK);
    CHECK_EQ_I64(test, container_bench_stop(1000u), EVTEST_OK);
    CHECK_EQ_I64(test, container_bench_restart(2u), EVTEST_OK);
    CHECK(test, holds(RUN_REFUSED, &refused, sizeof refused));
    CHECK_EQ_U64(test, container_bench_slot(1000u)->state, RUN_STATE_UNKNOWN);
    CHECK_EQ_U64(test, container_bench_slot(refused.run_id)->state, RUN_STATE_UNKNOWN);
    CHECK_EQ_U64(test, run_keep_helpers(container_bench_table()), 0u);
}

CTEST_SUITE("run_container_restart",
            {"a_restart_kills_the_container_of_every_open_run", t_a_restart_kills_the_container_of_every_open_run},
            {"a_restart_never_kills_a_harvest_a_scan_or_a_foreign_name", t_a_restart_never_kills_a_harvest_a_scan_or_a_foreign_name},
            {"a_restart_with_no_open_run_sends_nothing", t_a_restart_with_no_open_run_sends_nothing},
            {"a_restart_during_a_stop_refuses_the_second_helper", t_a_restart_during_a_stop_refuses_the_second_helper})
