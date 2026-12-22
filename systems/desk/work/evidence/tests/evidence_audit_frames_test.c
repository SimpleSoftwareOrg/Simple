#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/evidence/tests/evidence_bench.h"

static evidence_state evidence_audit_frames_saved;
static work_step evidence_audit_frames_steps[2];
static evidence_item evidence_audit_frames_items[4];

static void evidence_audit_frames_snapshot(void) {
    memcpy(&evidence_audit_frames_saved, evidence_bench_state(), sizeof evidence_audit_frames_saved);
}

static void evidence_audit_frames_expect_same(ctest_t *test) {
    CHECK_EQ_U64(test, evidence_bench_outputs(), 0);
    CHECK_EQ_MEM(test, evidence_bench_state(), sizeof evidence_audit_frames_saved,
                 &evidence_audit_frames_saved, sizeof evidence_audit_frames_saved);
}

static void evidence_audit_frames_open_readback(ctest_t *test) {
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_start_run(1, 1, 2, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_audit_readback_started(1, evidence_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_end_run(1, 1, evidence_bench_time_us(2)), EVTEST_OK);
}

static void evidence_audit_frames_landmark_step_dropped(ctest_t *test) {
    evidence_bench_frame_args frame = {.hash_seed = 1, .step_num = GUEST_SCREEN_LANDMARK_STEP,
                                       .time_us = evidence_bench_time_us(1)};
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_start_run(1, 1, 2, evidence_bench_time_us(0)), EVTEST_OK);
    evidence_audit_frames_snapshot();
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    evidence_audit_frames_expect_same(test);
    CHECK_EQ_U64(test, evidence_frame_count(evidence_bench_state()), 0);
}

static void evidence_audit_frames_no_active_or_readback_dropped(ctest_t *test) {
    evidence_bench_frame_args frame = {.hash_seed = 1, .step_num = 0, .time_us = evidence_bench_time_us(1)};
    CHECK(test, evidence_bench_open());
    evidence_audit_frames_snapshot();
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    evidence_audit_frames_expect_same(test);
    CHECK_EQ_U64(test, evidence_frame_count(evidence_bench_state()), 0);
}

static void evidence_audit_frames_unknown_active_run_dropped(ctest_t *test) {
    static evidence_state state;
    evidence_bench_frame_args frame = {.hash_seed = 1, .step_num = 0, .time_us = evidence_bench_time_us(1)};
    memset(&state, 0, sizeof state);
    state.has_active_run = 1;
    state.active_run_id = 77;
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&state));
    evidence_audit_frames_snapshot();
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    evidence_audit_frames_expect_same(test);
    CHECK_EQ_U64(test, evidence_frame_count(evidence_bench_state()), 0);
}

static void evidence_audit_frames_unknown_readback_run_dropped(ctest_t *test) {
    static evidence_state state;
    evidence_bench_frame_args frame = {.hash_seed = 1, .step_num = 0, .time_us = evidence_bench_time_us(1)};
    memset(&state, 0, sizeof state);
    state.has_active_rb = 1;
    state.active_rb_run_id = 77;
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&state));
    evidence_audit_frames_snapshot();
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    evidence_audit_frames_expect_same(test);
    CHECK_EQ_U64(test, evidence_frame_count(evidence_bench_state()), 0);
}

static void evidence_audit_frames_large_step_uses_current(ctest_t *test) {
    evidence_bench_frame_args frame = {.hash_seed = 14, .step_num = 1000, .time_us = evidence_bench_time_us(2)};
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_start_run(4, 1, 2, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_audit_step_started(4, 2, WORK_PHASE_ACT, evidence_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 4, evidence_audit_frames_items, 4), 1);
    CHECK_EQ_U64(test, evidence_audit_frames_items[0].step_index, 2);
    CHECK_EQ_U64(test, evidence_audit_frames_items[0].retention_class, WORK_RETENTION_KEEP);
}

static void evidence_audit_frames_large_step_invalid_current_dropped(ctest_t *test) {
    static evidence_state state;
    evidence_bench_frame_args frame = {.hash_seed = 15, .step_num = 1000, .time_us = evidence_bench_time_us(1)};
    memset(&state, 0, sizeof state);
    state.run_count = 1;
    state.next_run_order = 1;
    state.has_active_run = 1;
    state.active_run_id = 1;
    state.current_step_index = 64;
    state.runs[0].used = 1;
    state.runs[0].run_id = 1;
    state.runs[0].order_rank = 1;
    state.runs[0].active = 1;
    CHECK(test, evidence_bench_open());
    CHECK(test, evidence_bench_preset(&state));
    evidence_audit_frames_snapshot();
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    evidence_audit_frames_expect_same(test);
    CHECK_EQ_U64(test, evidence_frame_count(evidence_bench_state()), 0);
}

static void evidence_audit_frames_locate_phase_gets_keep_class(ctest_t *test) {
    evidence_bench_frame_args frame = {.hash_seed = 11, .step_num = 0, .time_us = evidence_bench_time_us(3)};
    memset(evidence_audit_frames_steps, 0, sizeof evidence_audit_frames_steps);
    evidence_audit_frames_steps[0].kind = WORK_STEP_MOVE;
    evidence_audit_frames_steps[0].flags = WORK_STEP_FLAG_LOCATE;
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_load_playbook(5, evidence_audit_frames_steps, 1,
                                                    evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_start_run(1, 5, 6, evidence_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_audit_step_started(1, 0, WORK_PHASE_LOCATE, evidence_bench_time_us(2)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 1, evidence_audit_frames_items, 4), 1);
    CHECK_EQ_U64(test, evidence_audit_frames_items[0].step_index, 0);
    CHECK_EQ_U64(test, evidence_audit_frames_items[0].retention_class, WORK_RETENTION_KEEP);
}

static void evidence_audit_frames_unknown_phase_gets_step_class(ctest_t *test) {
    evidence_bench_frame_args frame = {.hash_seed = 12, .step_num = 0, .time_us = evidence_bench_time_us(3)};
    memset(evidence_audit_frames_steps, 0, sizeof evidence_audit_frames_steps);
    evidence_audit_frames_steps[0].kind = WORK_STEP_MOVE;
    evidence_audit_frames_steps[0].flags = WORK_STEP_FLAG_LANDMARK;
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_load_playbook(6, evidence_audit_frames_steps, 1,
                                                    evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_start_run(2, 6, 7, evidence_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_audit_step_started(2, 0, 5, evidence_bench_time_us(2)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 2, evidence_audit_frames_items, 4), 1);
    CHECK_EQ_U64(test, evidence_audit_frames_items[0].step_index, 0);
    CHECK_EQ_U64(test, evidence_audit_frames_items[0].retention_class, WORK_RETENTION_SHORT);
}

static void evidence_audit_frames_short_lived_defaults_short(ctest_t *test) {
    evidence_bench_frame_args frame = {.hash_seed = 13, .step_num = 0, .short_lived = 1,
                                       .time_us = evidence_bench_time_us(1)};
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_start_run(3, 1, 2, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 3, evidence_audit_frames_items, 4), 1);
    CHECK_EQ_U64(test, evidence_audit_frames_items[0].retention_class, WORK_RETENTION_SHORT);
}

static void evidence_audit_frames_duplicate_hash_one_removed_stays_present(ctest_t *test) {
    evidence_bench_frame_args frame = {.hash_seed = 20, .step_num = 0, .time_us = evidence_bench_time_us(0)};
    evidence_audit_removed_args removed = {.run_id = 1, .step_index = 0, .retention_class = WORK_RETENTION_KEEP,
                                           .hash_seed = 20, .removed_time_us = evidence_bench_time_us(100),
                                           .time_us = evidence_bench_time_us(11)};
    uint8_t hash[WORK_HASH_BYTES];
    evidence_bench_fill(hash, WORK_HASH_BYTES, 20);
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_start_run(1, 1, 2, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_audit_frame_removed(&removed), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_hash_fate(evidence_bench_state(), hash).status, EVIDENCE_FATE_PRESENT);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 1, evidence_audit_frames_items, 4), 2);
    CHECK_EQ_U64(test, evidence_audit_frames_items[0].removed, 1);
    CHECK_EQ_U64(test, evidence_audit_frames_items[1].removed, 0);
}

static void evidence_audit_frames_readback_after_run_ended_indexed(ctest_t *test) {
    evidence_bench_frame_args frame = {.hash_seed = 5, .step_num = 0, .time_us = evidence_bench_time_us(3)};
    evidence_run_info info;
    evidence_audit_frames_open_readback(test);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 1, evidence_audit_frames_items, 4), 1);
    CHECK_EQ_U64(test, evidence_audit_frames_items[0].step_index, 0);
    CHECK_EQ_U64(test, evidence_audit_frames_items[0].retention_class, WORK_RETENTION_KEEP);
    CHECK(test, evidence_get_run(evidence_bench_state(), 1, &info));
    CHECK_EQ_U64(test, info.active, 0);
    CHECK_EQ_U64(test, info.frame_count, 1);
}

static void evidence_audit_frames_readback_ended_stops_indexing(ctest_t *test) {
    evidence_bench_frame_args frame = {.hash_seed = 5, .step_num = 0, .time_us = evidence_bench_time_us(4)};
    evidence_audit_frames_open_readback(test);
    CHECK_EQ_I64(test, evidence_audit_readback_ended(1, evidence_bench_time_us(3)), EVTEST_OK);
    evidence_audit_frames_snapshot();
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    evidence_audit_frames_expect_same(test);
    CHECK_EQ_U64(test, evidence_frame_count(evidence_bench_state()), 0);
}

CTEST_SUITE("evidence_audit_frames",
            {"evidence_audit_frames_landmark_step_dropped",
             evidence_audit_frames_landmark_step_dropped},
            {"evidence_audit_frames_no_active_or_readback_dropped",
             evidence_audit_frames_no_active_or_readback_dropped},
            {"evidence_audit_frames_unknown_active_run_dropped",
             evidence_audit_frames_unknown_active_run_dropped},
            {"evidence_audit_frames_unknown_readback_run_dropped",
             evidence_audit_frames_unknown_readback_run_dropped},
            {"evidence_audit_frames_large_step_uses_current",
             evidence_audit_frames_large_step_uses_current},
            {"evidence_audit_frames_large_step_invalid_current_dropped",
             evidence_audit_frames_large_step_invalid_current_dropped},
            {"evidence_audit_frames_locate_phase_gets_keep_class",
             evidence_audit_frames_locate_phase_gets_keep_class},
            {"evidence_audit_frames_unknown_phase_gets_step_class",
             evidence_audit_frames_unknown_phase_gets_step_class},
            {"evidence_audit_frames_short_lived_defaults_short",
             evidence_audit_frames_short_lived_defaults_short},
            {"evidence_audit_frames_duplicate_hash_one_removed_stays_present",
             evidence_audit_frames_duplicate_hash_one_removed_stays_present},
            {"evidence_audit_frames_readback_after_run_ended_indexed",
             evidence_audit_frames_readback_after_run_ended_indexed},
            {"evidence_audit_frames_readback_ended_stops_indexing",
             evidence_audit_frames_readback_ended_stops_indexing})
