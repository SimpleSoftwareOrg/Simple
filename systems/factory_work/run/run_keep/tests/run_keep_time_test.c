#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_keep/tests/run_bench.h"

static void t_the_deadline_sends_one_kill_then_loses_the_run(ctest_t *test) {
    proc_kill_wanted kill = {.starts = 1u, .run_id = 1u, .grace_ms = RUN_KEEP_GRACE_MS, .reason = PROC_KILL_TIMEOUT_POLICY};
    run_lost lost = {.task_id = 7u, .run_id = 1u, .starts = 1u, .request_kind = RUN_PROC_KILL_WANTED,
                     .reason = RUN_LOST_DEADLINE};
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_tick(7u, 100u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 1u);
    CHECK(test, run_bench_wake_is(0u, 1u, 100u));
    CHECK_EQ_I64(test, run_bench_tick(0u, 101u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 2u);
    CHECK(test, run_bench_is(0u, RUN_PROC_KILL_WANTED, &kill, sizeof kill));
    CHECK(test, run_bench_wake_is(1u, RUN_KEEP_MARGIN_S, 101u));
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_REQUESTED);
    CHECK_EQ_I64(test, run_bench_tick(6u, 108u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 1u);
    CHECK(test, run_bench_wake_is(0u, 1u, 108u));
    lost.request_seq = run_bench_slot(1u)->kill_seq;
    CHECK_EQ_I64(test, run_bench_tick(0u, 109u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 1u);
    CHECK(test, run_bench_is(0u, RUN_LOST, &lost, sizeof lost));
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_UNKNOWN);
    CHECK_EQ_I64(test, run_bench_tick(100u, 300u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 0u);
}

static void t_an_answer_before_the_deadline_stops_the_count(ctest_t *test) {
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_started(1u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_end(RUN_PROC_EXITED, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_tick(100u, 200u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 0u);
    CHECK_EQ_U64(test, run_keep_need(run_bench_table()).seconds, 0u);
}

static void t_the_drivers_answer_to_the_kill_ends_the_run(ctest_t *test) {
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_started(1u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_tick(20u, 100u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(1u)->killing, 1u);
    CHECK_EQ_I64(test, run_bench_end(RUN_PROC_TIMED_OUT, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_TIMED_OUT);
    CHECK_EQ_I64(test, run_bench_tick(100u, 300u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 0u);
}

static void t_a_restart_loses_every_open_run(ctest_t *test) {
    run_lost first = {.task_id = 7u, .run_id = 1u, .starts = 1u, .request_kind = RUN_PROC_START_WANTED,
                      .reason = RUN_LOST_RESTARTED};
    run_lost second = {.task_id = 8u, .run_id = 2u, .starts = 1u, .request_kind = RUN_PROC_START_WANTED,
                       .reason = RUN_LOST_RESTARTED};
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_want(2u, 8u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_started(2u), EVTEST_OK);
    first.request_seq = run_bench_slot(1u)->request_seq;
    second.request_seq = run_bench_slot(2u)->request_seq;
    CHECK_EQ_I64(test, run_bench_restart(2u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 2u);
    CHECK(test, run_bench_is(0u, RUN_LOST, &first, sizeof first));
    CHECK(test, run_bench_is(1u, RUN_LOST, &second, sizeof second));
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_UNKNOWN);
    CHECK_EQ_U64(test, run_bench_slot(2u)->state, RUN_STATE_UNKNOWN);
    CHECK_EQ_I64(test, run_bench_started(1u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_end(RUN_PROC_UNKNOWN, 2u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_UNKNOWN);
    CHECK_EQ_U64(test, run_bench_slot(2u)->state, RUN_STATE_UNKNOWN);
    CHECK_EQ_I64(test, run_bench_tick(20u, 400u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 0u);
}

static void t_a_restart_during_a_kill_names_the_kill(ctest_t *test) {
    run_lost lost = {.task_id = 7u, .run_id = 1u, .starts = 1u, .request_kind = RUN_PROC_KILL_WANTED,
                     .reason = RUN_LOST_RESTARTED};
    CHECK(test, run_bench_open());
    CHECK_EQ_I64(test, run_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_started(1u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_tick(20u, 100u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(1u)->killing, 1u);
    lost.request_seq = run_bench_slot(1u)->kill_seq;
    CHECK_EQ_I64(test, run_bench_restart(2u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 1u);
    CHECK(test, run_bench_is(0u, RUN_LOST, &lost, sizeof lost));
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_UNKNOWN);
}

CTEST_SUITE("run_keep_time",
            {"the_deadline_sends_one_kill_then_loses_the_run", t_the_deadline_sends_one_kill_then_loses_the_run},
            {"an_answer_before_the_deadline_stops_the_count", t_an_answer_before_the_deadline_stops_the_count},
            {"the_drivers_answer_to_the_kill_ends_the_run", t_the_drivers_answer_to_the_kill_ends_the_run},
            {"a_restart_loses_every_open_run", t_a_restart_loses_every_open_run},
            {"a_restart_during_a_kill_names_the_kill", t_a_restart_during_a_kill_names_the_kill})
