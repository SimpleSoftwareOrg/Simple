#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_keep/tests/run_bench.h"
#include "systems/factory_work/run/steps/steps.h"

enum { HALF = 5, FIRST_STEP_RUN = 100, LOST_AT_ONCE = 4, HELPED = 1, FILL_ROUNDS = 2 };

static uint64_t step_of(uint32_t number) {
    return steps_id(FIRST_STEP_RUN + number, STEPS_HARVEST);
}

static bool ten_live_with_a_helper(void) {
    proc_kill_wanted kill = {.starts = 1u, .run_id = HELPED, .grace_ms = 1000u, .reason = PROC_KILL_CANCEL};
    bool opened = run_keep_bench_open();
    for (uint32_t number = 1u; number <= HALF; number++) opened = opened && run_keep_bench_want(step_of(number), 7u) == EVTEST_OK;
    for (uint32_t number = 1u; number <= HALF; number++) opened = opened && run_keep_bench_want(number, 7u) == EVTEST_OK;
    opened = opened && run_bench_fold_stored(RUN_PROC_KILL_WANTED, &kill, sizeof kill) == EVTEST_OK;
    return opened && run_keep_bench_want(run_keep_helper_id(HELPED), 7u) == EVTEST_OK;
}

static uint32_t lost_ids(uint64_t *ids) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < run_bench_count(); index++) {
        const unsigned char *payload = NULL;
        run_lost lost;
        ev_head head;
        if (!evtest_output(&run_bench_kit.bench, index, &head, &payload) || head.kind != RUN_LOST) continue;
        memcpy(&lost, payload, sizeof lost);
        ids[found++] = lost.run_id;
    }
    return found;
}

static bool lost_are(const uint64_t *expected, uint32_t count) {
    uint64_t ids[RUN_KEEP_SLOTS];
    return lost_ids(ids) == count && memcmp(ids, expected, count * sizeof *ids) == 0;
}

static void t_a_restart_loses_four_runs_a_step_and_agents_first(ctest_t *test) {
    uint64_t boot[] = {1u, 2u, 3u, 4u};
    uint64_t next[] = {5u, step_of(1u), step_of(2u), step_of(3u)};
    uint64_t last[] = {step_of(4u), step_of(5u), run_keep_helper_id(HELPED)};
    CHECK(test, ten_live_with_a_helper());
    CHECK_EQ_I64(test, run_keep_bench_restart(2u), EVTEST_OK);
    CHECK(test, lost_are(boot, LOST_AT_ONCE));
    CHECK_EQ_U64(test, run_keep_active(run_bench_table()), 0u);
    CHECK_EQ_U64(test, run_keep_need(run_bench_table()).seconds, 1u);
    CHECK_EQ_I64(test, run_keep_bench_tick(1u, 100u), EVTEST_OK);
    CHECK(test, lost_are(next, LOST_AT_ONCE));
    CHECK_EQ_I64(test, run_keep_bench_tick(0u, 101u), EVTEST_OK);
    CHECK(test, lost_are(last, 3u));
    CHECK_EQ_U64(test, run_keep_need(run_bench_table()).seconds, 0u);
    CHECK_EQ_I64(test, run_keep_bench_tick(0u, 102u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 0u);
}

static void t_a_second_restart_before_the_first_tick_loses_each_run_once(ctest_t *test) {
    uint64_t second[] = {5u, 11u, step_of(1u), step_of(2u)};
    uint64_t rest[] = {step_of(3u), step_of(4u), step_of(5u), run_keep_helper_id(HELPED)};
    CHECK(test, ten_live_with_a_helper());
    CHECK_EQ_I64(test, run_keep_bench_restart(2u), EVTEST_OK);
    CHECK_EQ_I64(test, run_keep_bench_want(11u, 8u), EVTEST_OK);
    CHECK_EQ_I64(test, run_keep_bench_restart(3u), EVTEST_OK);
    CHECK(test, lost_are(second, LOST_AT_ONCE));
    CHECK_EQ_I64(test, run_keep_bench_tick(1u, 100u), EVTEST_OK);
    CHECK(test, lost_are(rest, LOST_AT_ONCE));
    CHECK_EQ_I64(test, run_keep_bench_tick(0u, 101u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 0u);
}

static void t_a_run_not_yet_lost_takes_no_place_and_keeps_its_slot(ctest_t *test) {
    CHECK(test, ten_live_with_a_helper());
    CHECK_EQ_I64(test, run_keep_bench_restart(2u), EVTEST_OK);
    for (uint64_t run_id = 20u; run_id < 20u + RUN_KEEP_ACTIVE_MAX; run_id++) {
        CHECK_EQ_I64(test, run_keep_bench_want(run_id, 9u), EVTEST_OK);
    }
    CHECK_EQ_U64(test, run_keep_active(run_bench_table()), RUN_KEEP_ACTIVE_MAX);
    CHECK_EQ_U64(test, run_bench_table()->refused, 0u);
    CHECK(test, run_keep_find(run_bench_table(), step_of(5u)) != NULL);
    CHECK_EQ_I64(test, run_keep_bench_want(step_of(5u), 9u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_table()->refused, 1u);
}

static void t_an_end_that_arrives_for_a_marked_run_leaves_nothing_to_report(ctest_t *test) {
    static const uint16_t ends[] = {RUN_PROC_UNKNOWN, RUN_PROC_EXITED, RUN_PROC_KILLED, RUN_PROC_TIMED_OUT,
                                    RUN_PROC_START_REFUSED};
    uint64_t left[] = {5u, run_keep_helper_id(HELPED)};
    CHECK(test, ten_live_with_a_helper());
    CHECK_EQ_I64(test, run_keep_bench_restart(2u), EVTEST_OK);
    for (uint32_t number = 0; number < 4u; number++) {
        CHECK_EQ_I64(test, run_bench_end(ends[number], step_of(number + 1u)), EVTEST_OK);
        CHECK_EQ_U64(test, run_bench_slot(step_of(number + 1u))->state, RUN_STATE_UNKNOWN);
    }
    CHECK_EQ_I64(test, run_bench_end(ends[4], step_of(5u)), EVTEST_OK);
    CHECK_EQ_I64(test, run_keep_bench_tick(1u, 100u), EVTEST_OK);
    CHECK(test, lost_are(left, 2u));
    CHECK_EQ_U64(test, run_keep_need(run_bench_table()).seconds, 0u);
}

static bool wanted(uint64_t first, uint32_t count) {
    bool sent = true;
    for (uint32_t number = 0u; number < count; number++) sent = sent && run_keep_bench_want(first + number, 9u) == EVTEST_OK;
    return sent;
}

static bool refused_for_place(uint64_t run_id) {
    run_refused refused = {.run_id = run_id, .task_id = 9u, .reason = RUN_REFUSED_AT_CAPACITY};
    return run_bench_count() == 1u && run_bench_is(0u, RUN_REFUSED, &refused, sizeof refused);
}

static void fills_the_table(ctest_t *test) {
    CHECK(test, run_keep_bench_open());
    for (uint32_t round = 1u; round <= FILL_ROUNDS; round++) {
        CHECK(test, wanted(100u * round, RUN_KEEP_ACTIVE_MAX));
        CHECK_EQ_I64(test, run_keep_bench_restart(round + 1u), EVTEST_OK);
    }
    CHECK(test, wanted(500u, RUN_KEEP_SLOTS - FILL_ROUNDS * (RUN_KEEP_ACTIVE_MAX - LOST_AT_ONCE)));
}

static void t_a_want_with_no_slot_left_is_refused_and_not_dropped(ctest_t *test) {
    fills_the_table(test);
    CHECK_EQ_I64(test, run_keep_bench_want(600u, 9u), EVTEST_OK);
    CHECK(test, refused_for_place(600u));
    CHECK_EQ_I64(test, run_keep_bench_want(run_keep_helper_id(500u), 9u), EVTEST_OK);
    CHECK(test, refused_for_place(run_keep_helper_id(500u)));
    CHECK_EQ_U64(test, run_bench_table()->dropped, 0u);
    CHECK_EQ_I64(test, run_keep_bench_tick(1u, 100u), EVTEST_OK);
    CHECK_EQ_I64(test, run_keep_bench_want(600u, 9u), EVTEST_OK);
    CHECK(test, run_bench_start_is(0u, 600u, 9u));
    CHECK(test, run_bench_slot(600u) != NULL);
    CHECK_EQ_U64(test, run_bench_table()->dropped, 0u);
}

static uint32_t still_marked(void) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < RUN_KEEP_SLOTS; index++) found += run_bench_table()->slots[index].unreported;
    return found;
}

static uint32_t seconds_until_all_reported(void) {
    uint32_t seconds = 0;
    while (still_marked() != 0u && run_keep_need(run_bench_table()).seconds == 1u) {
        if (run_keep_bench_tick(0u, 200u + seconds) != EVTEST_OK) break;
        seconds++;
    }
    return seconds;
}

static void t_four_quick_restarts_heal_without_anybody(ctest_t *test) {
    CHECK(test, run_keep_bench_open());
    for (uint32_t round = 1u; round <= 4u; round++) {
        CHECK(test, wanted(100u * round, RUN_KEEP_ACTIVE_MAX));
        CHECK_EQ_I64(test, run_keep_bench_restart(round + 1u), EVTEST_OK);
    }
    CHECK_EQ_U64(test, still_marked(), RUN_KEEP_SLOTS - LOST_AT_ONCE);
    CHECK_EQ_U64(test, seconds_until_all_reported(), 7u);
    CHECK_EQ_U64(test, still_marked(), 0u);
    CHECK_EQ_U64(test, run_keep_active(run_bench_table()), 0u);
    CHECK_EQ_U64(test, run_keep_need(run_bench_table()).seconds, 0u);
    CHECK(test, wanted(900u, RUN_KEEP_ACTIVE_MAX));
    CHECK_EQ_U64(test, run_keep_active(run_bench_table()), RUN_KEEP_ACTIVE_MAX);
}

CTEST_SUITE("run_keep_restart",
            {"four_quick_restarts_heal_without_anybody", t_four_quick_restarts_heal_without_anybody},
            {"a_restart_loses_four_runs_a_step_and_agents_first", t_a_restart_loses_four_runs_a_step_and_agents_first},
            {"a_second_restart_before_the_first_tick_loses_each_run_once",
             t_a_second_restart_before_the_first_tick_loses_each_run_once},
            {"a_run_not_yet_lost_takes_no_place_and_keeps_its_slot", t_a_run_not_yet_lost_takes_no_place_and_keeps_its_slot},
            {"an_end_that_arrives_for_a_marked_run_leaves_nothing_to_report",
             t_an_end_that_arrives_for_a_marked_run_leaves_nothing_to_report},
            {"a_want_with_no_slot_left_is_refused_and_not_dropped", t_a_want_with_no_slot_left_is_refused_and_not_dropped})
