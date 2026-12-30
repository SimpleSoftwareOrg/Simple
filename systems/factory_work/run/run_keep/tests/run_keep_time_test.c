#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_keep/tests/run_bench.h"

enum { IDLE_S = 2595, STALL_S = 600, QUIET_S = 7 };

static evtest_rc stop(uint64_t run_id) {
    proc_kill_wanted kill = {.starts = 1u, .run_id = run_id, .grace_ms = RUN_KEEP_GRACE_MS, .reason = PROC_KILL_CANCEL};
    return run_bench_fold_stored(RUN_PROC_KILL_WANTED, &kill, sizeof kill);
}

static void t_the_idle_time_before_a_run_is_not_taken_off_it(ctest_t *test) {
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_keep_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_started(1u), EVTEST_OK);
    CHECK_EQ_I64(test, run_keep_bench_tick(IDLE_S, 3000u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 1u);
    CHECK(test, run_bench_wake_is(0u, RUN_BENCH_DEADLINE_S, 3000u));
    CHECK_EQ_U64(test, run_bench_slot(1u)->left_s, RUN_BENCH_DEADLINE_S);
    CHECK_EQ_U64(test, run_bench_slot(1u)->killing, 0u);
    CHECK_EQ_I64(test, run_keep_bench_tick(RUN_BENCH_DEADLINE_S - 2u, 3008u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(1u)->killing, 0u);
    CHECK_EQ_I64(test, run_keep_bench_tick(0u, 3009u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(1u)->killing, 1u);
    CHECK_EQ_I64(test, evtest_kit_refold(&run_bench_kit), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(1u)->killing, 1u);
}

static void t_every_wait_starts_after_the_idle_time(ctest_t *test) {
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_keep_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_idle(), EVTEST_IDLE_OK);
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_keep_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_started(1u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_idle(), EVTEST_IDLE_OK);
    CHECK_EQ_I64(test, stop(1u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_idle(), EVTEST_IDLE_OK);
}

static void t_a_stall_expires_the_old_run_and_not_the_new_one(ctest_t *test) {
    proc_kill_wanted kill = {.starts = 1u, .run_id = 1u, .grace_ms = RUN_KEEP_GRACE_MS, .reason = PROC_KILL_TIMEOUT_POLICY};
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_keep_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_keep_bench_tick(0u, 100u), EVTEST_OK);
    CHECK_EQ_I64(test, run_keep_bench_want(2u, 8u), EVTEST_OK);
    CHECK(test, run_bench_wake_is(1u, 1u, 0u));
    CHECK_EQ_I64(test, run_keep_bench_tick(STALL_S, 701u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 2u);
    CHECK(test, run_bench_is(0u, RUN_PROC_KILL_WANTED, &kill, sizeof kill));
    CHECK_EQ_U64(test, run_bench_slot(2u)->killing, 0u);
    CHECK_EQ_U64(test, run_bench_slot(2u)->left_s, RUN_BENCH_DEADLINE_S);
    CHECK_EQ_I64(test, run_keep_bench_tick(STALL_S, 1302u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_REQUESTED);
    CHECK_EQ_U64(test, run_bench_slot(1u)->left_s, RUN_KEEP_MARGIN_S);
    CHECK_EQ_U64(test, run_bench_slot(2u)->killing, 1u);
    CHECK_EQ_I64(test, run_keep_bench_tick(STALL_S, 1903u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_UNKNOWN);
}

static bool stopped_after_a_quiet_time(void) {
    if (!run_keep_bench_open() || run_keep_bench_want(1u, 7u) != EVTEST_OK || run_bench_started(1u) != EVTEST_OK) return false;
    if (run_keep_bench_tick(0u, 100u) != EVTEST_OK || stop(1u) != EVTEST_OK) return false;
    return run_keep_bench_tick(QUIET_S, 108u) == EVTEST_OK;
}

static void t_a_stop_after_a_quiet_time_has_its_full_margin(ctest_t *test) {
    CHECK(test, stopped_after_a_quiet_time());
    CHECK_EQ_U64(test, run_bench_count(), 1u);
    CHECK(test, run_bench_wake_is(0u, RUN_KEEP_MARGIN_S, 108u));
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_STARTED);
    CHECK_EQ_I64(test, run_keep_bench_tick(RUN_KEEP_MARGIN_S - 2u, 115u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_STARTED);
    CHECK_EQ_I64(test, run_bench_end(RUN_PROC_KILLED, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_KILLED);
    CHECK_EQ_I64(test, evtest_kit_refold(&run_bench_kit), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_KILLED);
}

static void t_a_late_answer_leaves_a_lost_run_alone(ctest_t *test) {
    run_slot lost;
    CHECK(test, stopped_after_a_quiet_time());
    CHECK_EQ_I64(test, run_keep_bench_tick(RUN_KEEP_MARGIN_S - 1u, 116u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_UNKNOWN);
    lost = *run_bench_slot(1u);
    CHECK_EQ_I64(test, run_bench_end(RUN_PROC_KILLED, 1u), EVTEST_OK);
    CHECK_EQ_MEM(test, run_bench_slot(1u), sizeof lost, &lost, sizeof lost);
    CHECK_EQ_U64(test, run_bench_table()->strays, 1u);
    CHECK_EQ_U64(test, run_keep_count(run_bench_table(), RUN_STATE_UNKNOWN), 1u);
    CHECK_EQ_U64(test, run_keep_count(run_bench_table(), RUN_STATE_KILLED), 0u);
}

static void t_the_deadline_sends_one_kill_then_loses_the_run(ctest_t *test) {
    proc_kill_wanted kill = {.starts = 1u, .run_id = 1u, .grace_ms = RUN_KEEP_GRACE_MS, .reason = PROC_KILL_TIMEOUT_POLICY};
    run_lost lost = {.task_id = 7u, .run_id = 1u, .starts = 1u, .request_kind = RUN_PROC_KILL_WANTED,
                     .reason = RUN_LOST_DEADLINE};
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_keep_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_keep_bench_tick(0u, 92u), EVTEST_OK);
    CHECK(test, run_bench_wake_is(0u, RUN_BENCH_DEADLINE_S, 92u));
    CHECK_EQ_I64(test, run_keep_bench_tick(7u, 100u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 1u);
    CHECK(test, run_bench_wake_is(0u, 1u, 100u));
    CHECK_EQ_I64(test, run_keep_bench_tick(0u, 101u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 2u);
    CHECK(test, run_bench_is(0u, RUN_PROC_KILL_WANTED, &kill, sizeof kill));
    CHECK(test, run_bench_wake_is(1u, 1u, 101u));
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_REQUESTED);
    CHECK_EQ_I64(test, run_keep_bench_tick(0u, 102u), EVTEST_OK);
    CHECK(test, run_bench_wake_is(0u, RUN_KEEP_MARGIN_S, 102u));
    CHECK_EQ_I64(test, run_keep_bench_tick(6u, 109u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 1u);
    CHECK(test, run_bench_wake_is(0u, 1u, 109u));
    lost.request_seq = run_bench_slot(1u)->kill_seq;
    CHECK_EQ_I64(test, run_keep_bench_tick(0u, 110u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 1u);
    CHECK(test, run_bench_is(0u, RUN_LOST, &lost, sizeof lost));
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_UNKNOWN);
    CHECK_EQ_I64(test, run_keep_bench_tick(100u, 300u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 0u);
}

static void t_an_answer_before_the_deadline_stops_the_count(ctest_t *test) {
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_keep_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_started(1u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_end(RUN_PROC_EXITED, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, run_keep_bench_tick(100u, 200u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 0u);
    CHECK_EQ_U64(test, run_keep_need(run_bench_table()).seconds, 0u);
}

static void t_the_drivers_answer_to_the_kill_ends_the_run(ctest_t *test) {
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_keep_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_started(1u), EVTEST_OK);
    CHECK_EQ_I64(test, run_keep_bench_tick(0u, 79u), EVTEST_OK);
    CHECK_EQ_I64(test, run_keep_bench_tick(20u, 100u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(1u)->killing, 1u);
    CHECK_EQ_I64(test, run_bench_end(RUN_PROC_TIMED_OUT, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_TIMED_OUT);
    CHECK_EQ_I64(test, run_keep_bench_tick(100u, 300u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 0u);
}

static void t_a_restart_loses_every_open_run(ctest_t *test) {
    run_lost first = {.task_id = 7u, .run_id = 1u, .starts = 1u, .request_kind = RUN_PROC_START_WANTED,
                      .reason = RUN_LOST_RESTARTED};
    run_lost second = {.task_id = 8u, .run_id = 2u, .starts = 1u, .request_kind = RUN_PROC_START_WANTED,
                       .reason = RUN_LOST_RESTARTED};
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_keep_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_keep_bench_want(2u, 8u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_started(2u), EVTEST_OK);
    first.request_seq = run_bench_slot(1u)->request_seq;
    second.request_seq = run_bench_slot(2u)->request_seq;
    CHECK_EQ_I64(test, run_keep_bench_restart(2u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 2u);
    CHECK(test, run_bench_is(0u, RUN_LOST, &first, sizeof first));
    CHECK(test, run_bench_is(1u, RUN_LOST, &second, sizeof second));
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_UNKNOWN);
    CHECK_EQ_U64(test, run_bench_slot(2u)->state, RUN_STATE_UNKNOWN);
    CHECK_EQ_I64(test, run_bench_started(1u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_end(RUN_PROC_UNKNOWN, 2u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_UNKNOWN);
    CHECK_EQ_U64(test, run_bench_slot(2u)->state, RUN_STATE_UNKNOWN);
    CHECK_EQ_I64(test, run_keep_bench_tick(20u, 400u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 0u);
}

static void t_a_restart_during_a_kill_names_the_kill(ctest_t *test) {
    run_lost lost = {.task_id = 7u, .run_id = 1u, .starts = 1u, .request_kind = RUN_PROC_KILL_WANTED,
                     .reason = RUN_LOST_RESTARTED};
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_keep_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_started(1u), EVTEST_OK);
    CHECK_EQ_I64(test, run_keep_bench_tick(0u, 79u), EVTEST_OK);
    CHECK_EQ_I64(test, run_keep_bench_tick(20u, 100u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(1u)->killing, 1u);
    lost.request_seq = run_bench_slot(1u)->kill_seq;
    CHECK_EQ_I64(test, run_keep_bench_restart(2u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 1u);
    CHECK(test, run_bench_is(0u, RUN_LOST, &lost, sizeof lost));
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_UNKNOWN);
}

static uint32_t killing(void) {
    uint32_t found = 0;
    for (uint64_t run_id = 1u; run_id <= RUN_KEEP_ACTIVE_MAX; run_id++) found += run_bench_slot(run_id)->killing;
    return found;
}

static void due_at_once(ctest_t *test) {
    CHECK(test, run_keep_bench_open());
    for (uint64_t run_id = 1u; run_id <= RUN_KEEP_ACTIVE_MAX; run_id++) {
        CHECK_EQ_I64(test, run_keep_bench_want(run_id, 7u), EVTEST_OK);
    }
    CHECK_EQ_I64(test, run_keep_bench_tick(0u, 100u), EVTEST_OK);
}

static void four_more(ctest_t *test, uint32_t tick, uint32_t killed, uint32_t lost) {
    CHECK_EQ_I64(test, run_keep_bench_tick(STALL_S, 1000u + tick), EVTEST_OK);
    CHECK(test, run_bench_count() <= 2u * RUN_KEEP_TICK_MAX + 1u);
    CHECK_EQ_U64(test, killing(), killed);
    CHECK_EQ_U64(test, run_keep_count(run_bench_table(), RUN_STATE_UNKNOWN), lost);
}

static void t_many_deadlines_at_once_are_taken_four_a_tick(ctest_t *test) {
    uint32_t killed[] = {4u, 8u, 12u, 16u, 17u, 17u, 17u};
    uint32_t lost[] = {0u, 0u, 4u, 8u, 12u, 16u, 17u};
    due_at_once(test);
    for (uint32_t tick = 0; tick < sizeof killed / sizeof killed[0]; tick++) {
        four_more(test, tick, killed[tick], lost[tick]);
    }
    CHECK_EQ_U64(test, run_keep_need(run_bench_table()).seconds, 0u);
    CHECK_EQ_U64(test, run_bench_table()->strays, 0u);
    CHECK_EQ_I64(test, evtest_kit_refold(&run_bench_kit), EVTEST_OK);
    CHECK_EQ_U64(test, run_keep_count(run_bench_table(), RUN_STATE_UNKNOWN), RUN_KEEP_ACTIVE_MAX);
}

CTEST_SUITE("run_keep_time",
            {"the_idle_time_before_a_run_is_not_taken_off_it", t_the_idle_time_before_a_run_is_not_taken_off_it},
            {"every_wait_starts_after_the_idle_time", t_every_wait_starts_after_the_idle_time},
            {"a_stall_expires_the_old_run_and_not_the_new_one", t_a_stall_expires_the_old_run_and_not_the_new_one},
            {"a_stop_after_a_quiet_time_has_its_full_margin", t_a_stop_after_a_quiet_time_has_its_full_margin},
            {"a_late_answer_leaves_a_lost_run_alone", t_a_late_answer_leaves_a_lost_run_alone},
            {"the_deadline_sends_one_kill_then_loses_the_run", t_the_deadline_sends_one_kill_then_loses_the_run},
            {"an_answer_before_the_deadline_stops_the_count", t_an_answer_before_the_deadline_stops_the_count},
            {"the_drivers_answer_to_the_kill_ends_the_run", t_the_drivers_answer_to_the_kill_ends_the_run},
            {"a_restart_loses_every_open_run", t_a_restart_loses_every_open_run},
            {"a_restart_during_a_kill_names_the_kill", t_a_restart_during_a_kill_names_the_kill},
            {"many_deadlines_at_once_are_taken_four_a_tick", t_many_deadlines_at_once_are_taken_four_a_tick})
