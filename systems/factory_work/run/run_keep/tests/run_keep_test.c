#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_keep/tests/run_bench.h"

enum { ONE_MORE = RUN_KEEP_ACTIVE_MAX + 1 };

static const uint16_t end_kinds[] = {RUN_PROC_EXITED, RUN_PROC_KILLED, RUN_PROC_TIMED_OUT, RUN_PROC_UNKNOWN};
static const uint8_t end_states[] = {RUN_STATE_EXITED, RUN_STATE_KILLED, RUN_STATE_TIMED_OUT, RUN_STATE_UNKNOWN};

static void t_a_want_becomes_one_start_request(ctest_t *test) {
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_keep_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 2u);
    CHECK(test, run_bench_start_is(0u, 1u, 7u));
    CHECK(test, run_bench_wake_is(1u, 1u, 0u));
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_REQUESTED);
    CHECK_EQ_U64(test, run_bench_slot(1u)->task_id, 7u);
    CHECK_EQ_U64(test, run_bench_slot(1u)->left_s, RUN_BENCH_DEADLINE_S);
    CHECK_EQ_U64(test, run_bench_slot(1u)->starts, 1u);
    CHECK_EQ_U64(test, run_keep_count(run_bench_table(), RUN_STATE_REQUESTED), 1u);
    CHECK_EQ_I64(test, run_keep_bench_want(2u, 7u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 1u);
    CHECK(test, run_bench_start_is(0u, 2u, 7u));
}

static void t_one_live_run_too_many_is_refused_at_capacity(ctest_t *test) {
    run_refused refused = {.run_id = ONE_MORE, .task_id = 7u, .reason = RUN_REFUSED_AT_CAPACITY};
    CHECK(test, run_keep_bench_open());
    for (uint64_t run_id = 1u; run_id <= RUN_KEEP_ACTIVE_MAX; run_id++) {
        CHECK_EQ_I64(test, run_keep_bench_want(run_id, 7u), EVTEST_OK);
    }
    CHECK_EQ_I64(test, run_keep_bench_want(ONE_MORE, 7u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 1u);
    CHECK(test, run_bench_is(0u, RUN_REFUSED, &refused, sizeof refused));
    CHECK(test, run_keep_find(run_bench_table(), ONE_MORE) == NULL);
    CHECK_EQ_U64(test, run_bench_table()->refused, 1u);
    CHECK_EQ_U64(test, run_keep_active(run_bench_table()), RUN_KEEP_ACTIVE_MAX);
    CHECK_EQ_I64(test, run_bench_end(RUN_PROC_EXITED, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, run_keep_bench_want(ONE_MORE, 7u), EVTEST_OK);
    CHECK(test, run_bench_start_is(0u, ONE_MORE, 7u));
}

static void t_a_known_run_is_refused_as_a_duplicate(ctest_t *test) {
    run_refused refused = {.run_id = 1u, .task_id = 9u, .reason = RUN_REFUSED_DUPLICATE};
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_keep_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_end(RUN_PROC_EXITED, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, run_keep_bench_want(1u, 9u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 1u);
    CHECK(test, run_bench_is(0u, RUN_REFUSED, &refused, sizeof refused));
    CHECK_EQ_U64(test, run_bench_slot(1u)->task_id, 7u);
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_EXITED);
}

static void t_each_driver_answer_moves_a_started_run(ctest_t *test) {
    CHECK(test, run_keep_bench_open());
    for (uint32_t index = 0; index < 4u; index++) {
        uint64_t run_id = index + 1u;
        CHECK_EQ_I64(test, run_keep_bench_want(run_id, 7u), EVTEST_OK);
        CHECK_EQ_I64(test, run_bench_started(run_id), EVTEST_OK);
        CHECK_EQ_U64(test, run_bench_slot(run_id)->state, RUN_STATE_STARTED);
        CHECK_EQ_I64(test, run_bench_end(end_kinds[index], run_id), EVTEST_OK);
        CHECK_EQ_U64(test, run_bench_count(), 0u);
        CHECK_EQ_U64(test, run_bench_slot(run_id)->state, end_states[index]);
        CHECK_EQ_U64(test, run_bench_slot(run_id)->left_s, 0u);
    }
    CHECK_EQ_U64(test, run_keep_active(run_bench_table()), 0u);
    CHECK_EQ_U64(test, run_bench_table()->strays, 0u);
}

static void t_a_refused_start_ends_a_requested_run_only(ctest_t *test) {
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_keep_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_end(RUN_PROC_START_REFUSED, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_REFUSED);
    CHECK_EQ_I64(test, run_keep_bench_want(2u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_started(2u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_end(RUN_PROC_START_REFUSED, 2u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(2u)->state, RUN_STATE_STARTED);
    CHECK_EQ_U64(test, run_bench_table()->strays, 1u);
}

static void t_a_late_answer_changes_nothing(ctest_t *test) {
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_keep_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_end(RUN_PROC_EXITED, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_end(RUN_PROC_KILLED, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_started(1u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_end(RUN_PROC_EXITED, 9u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_count(), 0u);
    CHECK_EQ_U64(test, run_bench_slot(1u)->state, RUN_STATE_EXITED);
    CHECK_EQ_U64(test, run_bench_table()->strays, 3u);
    CHECK_EQ_U64(test, run_keep_count(run_bench_table(), RUN_STATE_EXITED), 1u);
}

CTEST_SUITE("run_keep",
            {"a_want_becomes_one_start_request", t_a_want_becomes_one_start_request},
            {"one_live_run_too_many_is_refused_at_capacity", t_one_live_run_too_many_is_refused_at_capacity},
            {"a_known_run_is_refused_as_a_duplicate", t_a_known_run_is_refused_as_a_duplicate},
            {"each_driver_answer_moves_a_started_run", t_each_driver_answer_moves_a_started_run},
            {"a_refused_start_ends_a_requested_run_only", t_a_refused_start_ends_a_requested_run_only},
            {"a_late_answer_changes_nothing", t_a_late_answer_changes_nothing})
