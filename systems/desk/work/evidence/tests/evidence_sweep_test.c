#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/evidence/tests/evidence_bench.h"

static evidence_item sweep_items[4];

static void t_sweep_boundary_second_for_short_and_keep(ctest_t *test) {
    uint8_t classes[2] = {2, 1};
    evidence_bench_frame_args short_frame = {.hash_seed = 1, .step_num = 0, .time_us = evidence_bench_time_us(0)};
    evidence_bench_frame_args keep_frame = {.hash_seed = 2, .step_num = 1, .time_us = evidence_bench_time_us(0)};
    work_frame_removed removed;
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_set_classes(10, classes, 2, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_start_run(1, 10, 20, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&short_frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&keep_frame), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(86400)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 0);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(86401)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 1);
    CHECK(test, evidence_bench_get_removed_output(0, &removed));
    CHECK_EQ_U64(test, removed.run_id, 1);
    CHECK_EQ_U64(test, removed.step_index, 0);
    CHECK_EQ_U64(test, removed.retention_class, 2);
    CHECK_EQ_I64(test, removed.removed_time_us, evidence_bench_time_us(86401));
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(7776000)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 0);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(7776001)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 1);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 1, sweep_items, 4), 2);
    CHECK_EQ_U64(test, sweep_items[0].removed, 1);
    CHECK_EQ_U64(test, sweep_items[1].removed, 1);
}

static void t_sweep_respects_per_tick_limit_of_64(ctest_t *test) {
    uint8_t classes[1] = {2};
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_set_classes(12, classes, 1, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_start_run(9, 12, 13, evidence_bench_time_us(0)), EVTEST_OK);
    for (uint32_t index = 0; index < 70; index++) {
        evidence_bench_frame_args args = {.hash_seed = (uint8_t)(index + 1u), .step_num = 0,
                                          .time_us = evidence_bench_time_us(0)};
        CHECK_EQ_I64(test, evidence_bench_frame(&args), EVTEST_OK);
    }
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(86401)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 64);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(86402)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 6);
    CHECK_EQ_I64(test, evidence_bench_tick(evidence_bench_time_us(86403)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_bench_count_removed_outputs(), 0);
}

static void t_retention_setting_bounds_are_enforced(ctest_t *test) {
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_set_retention(3600, 604800, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_short_span_s(evidence_bench_state()), 3600);
    CHECK_EQ_U64(test, evidence_keep_span_s(evidence_bench_state()), 604800);
    CHECK_EQ_I64(test, evidence_bench_set_retention(3599, 604800, evidence_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_short_span_s(evidence_bench_state()), 3600);
    CHECK_EQ_I64(test, evidence_bench_set_retention(2592000, 604800, evidence_bench_time_us(2)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_short_span_s(evidence_bench_state()), 3600);
    CHECK_EQ_I64(test, evidence_bench_set_retention(2592000, 63072000, evidence_bench_time_us(3)), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_short_span_s(evidence_bench_state()), 2592000);
    CHECK_EQ_U64(test, evidence_keep_span_s(evidence_bench_state()), 63072000);
}

CTEST_SUITE("evidence_sweep",
            {"sweep_boundary_second_for_short_and_keep", t_sweep_boundary_second_for_short_and_keep},
            {"sweep_respects_per_tick_limit_of_64", t_sweep_respects_per_tick_limit_of_64},
            {"retention_setting_bounds_are_enforced", t_retention_setting_bounds_are_enforced})
