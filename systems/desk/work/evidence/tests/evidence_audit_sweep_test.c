#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/evidence/tests/evidence_bench.h"

static evidence_state evidence_audit_sweep_saved;
static evidence_item evidence_audit_sweep_items[2];

static void evidence_audit_sweep_snapshot(void) {
    memcpy(&evidence_audit_sweep_saved, evidence_bench_state(), sizeof evidence_audit_sweep_saved);
}

static void evidence_audit_sweep_expect_same(ctest_t *test) {
    CHECK_EQ_U64(test, evidence_bench_outputs(), 0);
    CHECK_EQ_MEM(test, evidence_bench_state(), sizeof evidence_audit_sweep_saved,
                 &evidence_audit_sweep_saved, sizeof evidence_audit_sweep_saved);
}

static void evidence_audit_sweep_open_short(ctest_t *test) {
    uint8_t classes[1] = {WORK_RETENTION_SHORT};
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_set_classes(11, classes, 1, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_start_run(1, 11, 20, evidence_bench_time_us(0)), EVTEST_OK);
}

static void evidence_audit_sweep_open_two_classes(ctest_t *test) {
    uint8_t classes[2] = {WORK_RETENTION_SHORT, WORK_RETENTION_KEEP};
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_set_classes(10, classes, 2, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_start_run(1, 10, 20, evidence_bench_time_us(0)), EVTEST_OK);
}

static void evidence_audit_sweep_removes_exactly_64_per_tick(ctest_t *test) {
    evidence_audit_sweep_open_short(test);
    for (uint32_t index = 0; index < 64; index++) {
        evidence_bench_frame_args args = {.hash_seed = (uint8_t)(index + 1u), .step_num = 0,
                                          .time_us = evidence_bench_time_us(0)};
        CHECK_EQ_I64(test, evidence_bench_frame(&args), EVTEST_OK);
    }
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(86401)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 64);
    CHECK_EQ_U64(test, evidence_frame_count(evidence_bench_state()), 64);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(86402)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 0);
}

static void evidence_audit_sweep_caps_65_frames_at_64(ctest_t *test) {
    evidence_fate fate;
    uint8_t first_hash[WORK_HASH_BYTES];
    uint8_t last_hash[WORK_HASH_BYTES];
    evidence_bench_fill(first_hash, WORK_HASH_BYTES, 1);
    evidence_bench_fill(last_hash, WORK_HASH_BYTES, 65);
    evidence_audit_sweep_open_short(test);
    for (uint32_t index = 0; index < 65; index++) {
        evidence_bench_frame_args args = {.hash_seed = (uint8_t)(index + 1u), .step_num = 0,
                                          .time_us = evidence_bench_time_us(0)};
        CHECK_EQ_I64(test, evidence_bench_frame(&args), EVTEST_OK);
    }
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(86401)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 64);
    fate = evidence_hash_fate(evidence_bench_state(), first_hash);
    CHECK_EQ_U64(test, fate.status, EVIDENCE_FATE_REMOVED);
    fate = evidence_hash_fate(evidence_bench_state(), last_hash);
    CHECK_EQ_U64(test, fate.status, EVIDENCE_FATE_PRESENT);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(86402)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 1);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(86403)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 0);
}

static void evidence_audit_sweep_no_removal_inside_keep_span(ctest_t *test) {
    evidence_bench_frame_args frame = {.hash_seed = 1, .step_num = 0, .time_us = evidence_bench_time_us(0)};
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_start_run(1, 1, 2, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(86401)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 0);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(7775999)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 0);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(7776000)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 0);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 1, evidence_audit_sweep_items, 2), 1);
    CHECK_EQ_U64(test, evidence_audit_sweep_items[0].removed, 0);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(7776001)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 1);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 1, evidence_audit_sweep_items, 2), 1);
    CHECK_EQ_U64(test, evidence_audit_sweep_items[0].removed, 1);
}

static void evidence_audit_sweep_clock_backwards_removes_nothing(ctest_t *test) {
    evidence_bench_frame_args frame = {.hash_seed = 2, .step_num = 0, .time_us = evidence_bench_time_us(100)};
    uint8_t hash[WORK_HASH_BYTES];
    evidence_fate fate;
    evidence_bench_fill(hash, WORK_HASH_BYTES, 2);
    evidence_audit_sweep_open_short(test);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(99)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 0);
    fate = evidence_hash_fate(evidence_bench_state(), hash);
    CHECK_EQ_U64(test, fate.status, EVIDENCE_FATE_PRESENT);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(100)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 0);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(100 + 86400)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 0);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(100 + 86401)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 1);
    fate = evidence_hash_fate(evidence_bench_state(), hash);
    CHECK_EQ_U64(test, fate.status, EVIDENCE_FATE_REMOVED);
}

static void evidence_audit_sweep_retention_change_applies_to_frames(ctest_t *test) {
    evidence_bench_frame_args short_frame = {.hash_seed = 1, .step_num = 0, .time_us = evidence_bench_time_us(0)};
    evidence_bench_frame_args keep_frame = {.hash_seed = 2, .step_num = 1, .time_us = evidence_bench_time_us(0)};
    uint8_t short_hash[WORK_HASH_BYTES];
    uint8_t keep_hash[WORK_HASH_BYTES];
    evidence_bench_fill(short_hash, WORK_HASH_BYTES, 1);
    evidence_bench_fill(keep_hash, WORK_HASH_BYTES, 2);
    evidence_audit_sweep_open_two_classes(test);
    CHECK_EQ_I64(test, evidence_bench_frame(&short_frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&keep_frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_set_retention(3600u, 604800u, evidence_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(3601)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 1);
    CHECK_EQ_U64(test, evidence_hash_fate(evidence_bench_state(), short_hash).status, EVIDENCE_FATE_REMOVED);
    CHECK_EQ_U64(test, evidence_hash_fate(evidence_bench_state(), keep_hash).status, EVIDENCE_FATE_PRESENT);
    CHECK_EQ_I64(test, evidence_bench_set_retention(2592000u, 63072000u, evidence_bench_time_us(2)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(7000000)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 0);
    CHECK_EQ_U64(test, evidence_hash_fate(evidence_bench_state(), keep_hash).status, EVIDENCE_FATE_PRESENT);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(63072001)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 1);
}

static void evidence_audit_sweep_short_and_keep_min_boundaries(ctest_t *test) {
    evidence_bench_frame_args short_frame = {.hash_seed = 3, .step_num = 0, .time_us = evidence_bench_time_us(0)};
    evidence_bench_frame_args keep_frame = {.hash_seed = 4, .step_num = 1, .time_us = evidence_bench_time_us(0)};
    evidence_audit_sweep_open_two_classes(test);
    CHECK_EQ_I64(test, evidence_bench_set_retention(3600u, 604800u, evidence_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&short_frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&keep_frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(3600)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 0);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(3601)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 1);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(604800)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 0);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(604801)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 1);
}

static void evidence_audit_sweep_short_and_keep_max_boundaries(ctest_t *test) {
    evidence_bench_frame_args short_frame = {.hash_seed = 5, .step_num = 0, .time_us = evidence_bench_time_us(0)};
    evidence_bench_frame_args keep_frame = {.hash_seed = 6, .step_num = 1, .time_us = evidence_bench_time_us(0)};
    evidence_audit_sweep_open_two_classes(test);
    CHECK_EQ_I64(test, evidence_bench_set_retention(2592000u, 63072000u, evidence_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&short_frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&keep_frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(2592000)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 0);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(2592001)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 1);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(63072000)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 0);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(63072001)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 1);
}

static void evidence_audit_sweep_duplicate_frame_hash_both_removed(ctest_t *test) {
    evidence_bench_frame_args frame = {.hash_seed = 9, .step_num = 0, .time_us = evidence_bench_time_us(0)};
    uint8_t hash[WORK_HASH_BYTES];
    evidence_fate fate;
    evidence_bench_fill(hash, WORK_HASH_BYTES, 9);
    evidence_audit_sweep_open_short(test);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 1, evidence_audit_sweep_items, 2), 2);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(86401)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 2);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 1, evidence_audit_sweep_items, 2), 2);
    CHECK_EQ_U64(test, evidence_audit_sweep_items[0].removed, 1);
    CHECK_EQ_U64(test, evidence_audit_sweep_items[1].removed, 1);
    fate = evidence_hash_fate(evidence_bench_state(), hash);
    CHECK_EQ_U64(test, fate.status, EVIDENCE_FATE_REMOVED);
}

static void evidence_audit_sweep_duplicate_frame_removed_keeps_first(ctest_t *test) {
    evidence_bench_frame_args frame = {.hash_seed = 3, .step_num = 0, .time_us = evidence_bench_time_us(0)};
    evidence_audit_removed_args first = {.run_id = 1, .step_index = 0, .retention_class = WORK_RETENTION_KEEP,
                                         .hash_seed = 3, .removed_time_us = evidence_bench_time_us(100),
                                         .time_us = evidence_bench_time_us(11)};
    evidence_audit_removed_args second = first;
    second.removed_time_us = evidence_bench_time_us(200);
    second.time_us = evidence_bench_time_us(12);
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_start_run(1, 1, 2, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_audit_frame_removed(&first), EVTEST_OK);
    evidence_audit_sweep_snapshot();
    CHECK_EQ_I64(test, evidence_audit_frame_removed(&second), EVTEST_OK);
    evidence_audit_sweep_expect_same(test);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 1, evidence_audit_sweep_items, 2), 1);
    CHECK_EQ_I64(test, evidence_audit_sweep_items[0].removed_time_us, evidence_bench_time_us(100));
}

static void evidence_audit_sweep_frame_removed_refuses_bad_fields(ctest_t *test) {
    evidence_bench_frame_args frame = {.hash_seed = 4, .step_num = 0, .time_us = evidence_bench_time_us(0)};
    evidence_audit_removed_args args = {.run_id = 1, .step_index = 0, .retention_class = WORK_RETENTION_KEEP,
                                        .hash_seed = 4, .removed_time_us = evidence_bench_time_us(100),
                                        .time_us = evidence_bench_time_us(11)};
    uint8_t hash[WORK_HASH_BYTES];
    evidence_bench_fill(hash, WORK_HASH_BYTES, 4);
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_start_run(1, 1, 2, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    evidence_audit_sweep_snapshot();
    args.step_index = WORK_STEP_INDEX_MAX + 1u;
    CHECK_EQ_I64(test, evidence_audit_frame_removed(&args), EVTEST_OK);
    evidence_audit_sweep_expect_same(test);
    args.step_index = 0;
    args.retention_class = 3;
    CHECK_EQ_I64(test, evidence_audit_frame_removed(&args), EVTEST_OK);
    evidence_audit_sweep_expect_same(test);
    args.retention_class = 0;
    CHECK_EQ_I64(test, evidence_audit_frame_removed(&args), EVTEST_OK);
    evidence_audit_sweep_expect_same(test);
    CHECK_EQ_U64(test, evidence_hash_fate(evidence_bench_state(), hash).status, EVIDENCE_FATE_PRESENT);
}

static void evidence_audit_sweep_frame_removed_ignores_unknown(ctest_t *test) {
    evidence_bench_frame_args frame = {.hash_seed = 5, .step_num = 0, .time_us = evidence_bench_time_us(0)};
    evidence_audit_removed_args args = {.run_id = 1, .step_index = 0, .retention_class = WORK_RETENTION_KEEP,
                                        .hash_seed = 5, .removed_time_us = evidence_bench_time_us(100),
                                        .time_us = evidence_bench_time_us(11)};
    uint8_t hash[WORK_HASH_BYTES];
    evidence_bench_fill(hash, WORK_HASH_BYTES, 5);
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_start_run(1, 1, 2, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame), EVTEST_OK);
    evidence_audit_sweep_snapshot();
    args.hash_seed = 6;
    CHECK_EQ_I64(test, evidence_audit_frame_removed(&args), EVTEST_OK);
    evidence_audit_sweep_expect_same(test);
    args.hash_seed = 5;
    args.run_id = 2;
    CHECK_EQ_I64(test, evidence_audit_frame_removed(&args), EVTEST_OK);
    evidence_audit_sweep_expect_same(test);
    args.run_id = 1;
    args.step_index = 1;
    CHECK_EQ_I64(test, evidence_audit_frame_removed(&args), EVTEST_OK);
    evidence_audit_sweep_expect_same(test);
    CHECK_EQ_U64(test, evidence_hash_fate(evidence_bench_state(), hash).status, EVIDENCE_FATE_PRESENT);
}

CTEST_SUITE("evidence_audit_sweep",
            {"evidence_audit_sweep_removes_exactly_64_per_tick",
             evidence_audit_sweep_removes_exactly_64_per_tick},
            {"evidence_audit_sweep_caps_65_frames_at_64",
             evidence_audit_sweep_caps_65_frames_at_64},
            {"evidence_audit_sweep_no_removal_inside_keep_span",
             evidence_audit_sweep_no_removal_inside_keep_span},
            {"evidence_audit_sweep_clock_backwards_removes_nothing",
             evidence_audit_sweep_clock_backwards_removes_nothing},
            {"evidence_audit_sweep_retention_change_applies_to_frames",
             evidence_audit_sweep_retention_change_applies_to_frames},
            {"evidence_audit_sweep_short_and_keep_min_boundaries",
             evidence_audit_sweep_short_and_keep_min_boundaries},
            {"evidence_audit_sweep_short_and_keep_max_boundaries",
             evidence_audit_sweep_short_and_keep_max_boundaries},
            {"evidence_audit_sweep_duplicate_frame_hash_both_removed",
             evidence_audit_sweep_duplicate_frame_hash_both_removed},
            {"evidence_audit_sweep_duplicate_frame_removed_keeps_first",
             evidence_audit_sweep_duplicate_frame_removed_keeps_first},
            {"evidence_audit_sweep_frame_removed_refuses_bad_fields",
             evidence_audit_sweep_frame_removed_refuses_bad_fields},
            {"evidence_audit_sweep_frame_removed_ignores_unknown",
             evidence_audit_sweep_frame_removed_ignores_unknown})
