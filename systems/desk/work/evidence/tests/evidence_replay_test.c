#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/evidence/tests/evidence_bench.h"

static evidence_state saved_state;
static evidence_item replay_items[4];

static void t_restart_never_removes_same_frame_twice(ctest_t *test) {
    uint8_t classes[2] = {2, 1};
    evidence_bench_frame_args short_frame = {.hash_seed = 41, .step_num = 0, .time_us = evidence_bench_time_us(10)};
    evidence_bench_frame_args keep_frame = {.hash_seed = 42, .step_num = 1, .time_us = evidence_bench_time_us(11)};
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_set_classes(7, classes, 2, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_start_run(11, 7, 8, evidence_bench_time_us(5)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&short_frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&keep_frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(86411)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 1);
    CHECK_EQ_I64(test, evidence_bench_restart(evidence_bench_time_us(86420)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(86500)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 0);
}

static void t_replay_after_sweep_matches_and_reports_removed(ctest_t *test) {
    uint8_t classes[2] = {2, 1};
    uint8_t short_hash[32];
    evidence_bench_frame_args short_frame = {.hash_seed = 61, .step_num = 0, .time_us = evidence_bench_time_us(0)};
    evidence_bench_frame_args keep_frame = {.hash_seed = 62, .step_num = 1, .time_us = evidence_bench_time_us(1)};
    evidence_fate fate;
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_set_classes(15, classes, 2, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_start_run(22, 15, 16, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&short_frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&keep_frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_end_run(22, 1, evidence_bench_time_us(5)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(86405)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 1);
    memcpy(&saved_state, evidence_bench_state(), sizeof saved_state);
    CHECK_EQ_I64(test, evtest_kit_refold(evidence_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, evidence_bench_state(), sizeof saved_state, &saved_state, sizeof saved_state);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 22, replay_items, 4), 2);
    CHECK_EQ_U64(test, replay_items[0].removed, 1);
    CHECK_EQ_I64(test, replay_items[0].removed_time_us, evidence_bench_time_us(86405));
    CHECK_EQ_U64(test, replay_items[1].removed, 0);
    evidence_bench_fill(short_hash, 32, 61);
    fate = evidence_hash_fate(evidence_bench_state(), short_hash);
    CHECK_EQ_U64(test, fate.status, 2);
    CHECK_EQ_I64(test, fate.removed_time_us, evidence_bench_time_us(86405));
}

CTEST_SUITE("evidence_replay",
            {"restart_never_removes_same_frame_twice", t_restart_never_removes_same_frame_twice},
            {"replay_after_sweep_matches_and_reports_removed", t_replay_after_sweep_matches_and_reports_removed})
