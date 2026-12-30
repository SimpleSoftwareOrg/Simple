#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_keep/tests/run_bench.h"

static void t_the_runs_of_a_task_are_listed(ctest_t *test) {
    uint64_t run_ids[4] = {0};
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_keep_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_keep_bench_want(2u, 8u), EVTEST_OK);
    CHECK_EQ_I64(test, run_keep_bench_want(3u, 7u), EVTEST_OK);
    CHECK_EQ_U64(test, run_keep_of_task(run_bench_table(), 7u, run_ids, 4u), 2u);
    CHECK_EQ_U64(test, run_ids[0], 1u);
    CHECK_EQ_U64(test, run_ids[1], 3u);
    CHECK_EQ_U64(test, run_keep_of_task(run_bench_table(), 8u, run_ids, 1u), 1u);
    CHECK_EQ_U64(test, run_ids[0], 2u);
    CHECK_EQ_U64(test, run_keep_of_task(run_bench_table(), 9u, run_ids, 4u), 0u);
    run_ids[1] = 0u;
    CHECK_EQ_U64(test, run_keep_of_task(run_bench_table(), 7u, run_ids, 1u), 2u);
    CHECK_EQ_U64(test, run_ids[1], 0u);
    CHECK_EQ_U64(test, run_keep_of_task(NULL, 7u, run_ids, 4u), 0u);
}

static void t_the_last_output_index_is_kept_per_stream(ctest_t *test) {
    uint32_t index = 99u;
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_keep_bench_want(1u, 7u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_started(1u), EVTEST_OK);
    CHECK(test, !run_keep_last_output(run_bench_slot(1u), PROC_STREAM_STDOUT, &index));
    CHECK_EQ_I64(test, run_bench_output(1u, PROC_STREAM_STDOUT, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_output(1u, PROC_STREAM_STDOUT, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_output(1u, PROC_STREAM_STDERR, 0u), EVTEST_OK);
    CHECK(test, run_keep_last_output(run_bench_slot(1u), PROC_STREAM_STDOUT, &index));
    CHECK_EQ_U64(test, index, 1u);
    CHECK(test, run_keep_last_output(run_bench_slot(1u), PROC_STREAM_STDERR, &index));
    CHECK_EQ_U64(test, index, 0u);
    CHECK_EQ_U64(test, run_bench_slot(1u)->chunks[0], 2u);
    CHECK_EQ_U64(test, run_bench_slot(1u)->chunks[1], 1u);
    CHECK(test, !run_keep_last_output(run_bench_slot(1u), 3u, &index));
    CHECK(test, !run_keep_last_output(NULL, PROC_STREAM_STDOUT, &index));
    CHECK_EQ_I64(test, run_bench_output(9u, PROC_STREAM_STDOUT, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_table()->strays, 1u);
}

static void t_the_counts_follow_every_state(ctest_t *test) {
    CHECK(test, run_keep_bench_open());
    for (uint64_t run_id = 1u; run_id <= 4u; run_id++) {
        CHECK_EQ_I64(test, run_keep_bench_want(run_id, 7u), EVTEST_OK);
    }
    CHECK_EQ_I64(test, run_bench_started(2u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_started(3u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_end(RUN_PROC_EXITED, 3u), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_end(RUN_PROC_START_REFUSED, 4u), EVTEST_OK);
    CHECK_EQ_U64(test, run_keep_count(run_bench_table(), RUN_STATE_REQUESTED), 1u);
    CHECK_EQ_U64(test, run_keep_count(run_bench_table(), RUN_STATE_STARTED), 1u);
    CHECK_EQ_U64(test, run_keep_count(run_bench_table(), RUN_STATE_EXITED), 1u);
    CHECK_EQ_U64(test, run_keep_count(run_bench_table(), RUN_STATE_REFUSED), 1u);
    CHECK_EQ_U64(test, run_keep_count(run_bench_table(), RUN_STATE_FREE), 0u);
    CHECK_EQ_U64(test, run_keep_count(run_bench_table(), RUN_STATE_COUNT), 0u);
    CHECK_EQ_U64(test, run_keep_active(run_bench_table()), 2u);
}

static void t_the_oldest_ended_run_makes_room_when_the_table_is_full(ctest_t *test) {
    CHECK(test, run_keep_bench_open());
    for (uint64_t run_id = 1u; run_id <= RUN_KEEP_SLOTS; run_id++) {
        CHECK_EQ_I64(test, run_keep_bench_want(run_id, 7u), EVTEST_OK);
        CHECK_EQ_I64(test, run_bench_end(RUN_PROC_EXITED, run_id), EVTEST_OK);
    }
    CHECK_EQ_U64(test, run_keep_count(run_bench_table(), RUN_STATE_EXITED), RUN_KEEP_SLOTS);
    CHECK_EQ_I64(test, run_keep_bench_want(33u, 7u), EVTEST_OK);
    CHECK(test, run_bench_start_is(0u, 33u, 7u));
    CHECK(test, run_keep_find(run_bench_table(), 1u) == NULL);
    CHECK(test, run_keep_find(run_bench_table(), 33u) == &run_bench_table()->slots[0]);
    CHECK_EQ_U64(test, run_bench_slot(33u)->state, RUN_STATE_REQUESTED);
    CHECK_EQ_U64(test, run_keep_count(run_bench_table(), RUN_STATE_EXITED), RUN_KEEP_SLOTS - 1u);
    CHECK_EQ_U64(test, run_bench_table()->dropped, 0u);
}

static void t_a_stored_start_for_a_known_run_is_dropped(ctest_t *test) {
    unsigned char record[PROC_START_WANTED_BYTES + 1u] = {0};
    proc_start_wanted start = {.run_id = 1u, .corr_id = 7u, .wall_limit_ms = UINT32_MAX, .program_bytes = 1};
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_keep_bench_want(1u, 7u), EVTEST_OK);
    memcpy(record, &start, sizeof start);
    record[sizeof start] = 'a';
    CHECK_EQ_I64(test, run_bench_fold_stored(RUN_PROC_START_WANTED, record, sizeof record), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_table()->dropped, 1u);
    start.run_id = 2u;
    memcpy(record, &start, sizeof start);
    CHECK_EQ_I64(test, run_bench_fold_stored(RUN_PROC_START_WANTED, record, sizeof record), EVTEST_OK);
    CHECK_EQ_U64(test, run_bench_slot(2u)->left_s, 4294976u);
    CHECK_EQ_U64(test, run_bench_slot(2u)->task_id, 7u);
}

CTEST_SUITE("run_keep_select",
            {"the_runs_of_a_task_are_listed", t_the_runs_of_a_task_are_listed},
            {"the_last_output_index_is_kept_per_stream", t_the_last_output_index_is_kept_per_stream},
            {"the_counts_follow_every_state", t_the_counts_follow_every_state},
            {"the_oldest_ended_run_makes_room_when_the_table_is_full",
             t_the_oldest_ended_run_makes_room_when_the_table_is_full},
            {"a_stored_start_for_a_known_run_is_dropped", t_a_stored_start_for_a_known_run_is_dropped})
