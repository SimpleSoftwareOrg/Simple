#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/evidence/tests/evidence_bench.h"

static work_step list_steps[2];
static evidence_item list_items[8];
static evidence_run_info list_info;

static void record_ordered_run(ctest_t *test) {
    evidence_bench_frame_args frame_one = {.hash_seed = 10, .step_num = 0, .time_us = evidence_bench_time_us(10)};
    evidence_bench_frame_args frame_two = {.hash_seed = 20, .step_num = 1, .time_us = evidence_bench_time_us(20)};
    evidence_bench_verify_args ask = {.run_id = 7, .step_index = 0, .question_code = 3, .hash_seed = 10,
                                      .time_us = evidence_bench_time_us(15)};
    evidence_bench_verify_args ans = {.run_id = 7, .step_index = 0, .question_code = 3, .answer_code = 1,
                                      .hash_seed = 10, .tokens_in = 120, .tokens_out = 30,
                                      .time_us = evidence_bench_time_us(16)};
    memset(list_steps, 0, sizeof list_steps);
    list_steps[0].kind = 1;
    list_steps[1].kind = 2;
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_load_playbook(5, list_steps, 2, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_start_run(7, 5, 9, evidence_bench_time_us(5)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame_one), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_verify_asked(&ask), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_verify_usage(&ans), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame_two), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_end_run(7, 1, evidence_bench_time_us(25)), EVTEST_OK);
}

static void t_list_returns_frames_and_verifies_in_order(ctest_t *test) {
    uint8_t expected[32];
    uint64_t total_in = 0;
    uint64_t total_out = 0;
    record_ordered_run(test);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 7, list_items, 8), 3);
    CHECK_EQ_U64(test, list_items[0].kind, 1);
    CHECK_EQ_U64(test, list_items[0].step_index, 0);
    CHECK_EQ_U64(test, list_items[1].kind, 2);
    CHECK_EQ_U64(test, list_items[1].question_code, 3);
    CHECK_EQ_U64(test, list_items[1].answer_code, 1);
    CHECK_EQ_U64(test, list_items[1].tokens_in, 120);
    CHECK_EQ_U64(test, list_items[1].tokens_out, 30);
    CHECK_EQ_U64(test, list_items[2].kind, 1);
    CHECK_EQ_U64(test, list_items[2].step_index, 1);
    evidence_bench_fill(expected, 32, 9);
    CHECK(test, evidence_get_run(evidence_bench_state(), 7, &list_info));
    CHECK_EQ_MEM(test, list_info.approval_hash, 32, expected, 32);
    CHECK_EQ_U64(test, list_info.playbook_version, 1);
    CHECK(test, list_info.first_seq > 0 && list_info.last_seq > list_info.first_seq);
    CHECK(test, evidence_run_tokens(evidence_bench_state(), 7, &total_in, &total_out));
    CHECK_EQ_U64(test, total_in, 120);
    CHECK_EQ_U64(test, total_out, 30);
}

static void t_verify_without_tokens_keeps_zero_totals(ctest_t *test) {
    evidence_bench_verify_args ask = {.run_id = 3, .step_index = 0, .question_code = 1, .hash_seed = 4,
                                      .time_us = evidence_bench_time_us(10)};
    evidence_bench_verify_args ans = {.run_id = 3, .step_index = 0, .question_code = 1, .answer_code = 1,
                                      .hash_seed = 4, .time_us = evidence_bench_time_us(11)};
    evidence_bench_verify_args extra = {.run_id = 3, .step_index = 1, .question_code = 6, .answer_code = 2,
                                        .hash_seed = 8, .tokens_in = 40, .tokens_out = 15,
                                        .time_us = evidence_bench_time_us(12)};
    uint64_t total_in = 99;
    uint64_t total_out = 99;
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_start_run(3, 1, 2, evidence_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_verify_asked(&ask), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_verify_answered(&ans), EVTEST_OK);
    CHECK(test, evidence_run_tokens(evidence_bench_state(), 3, &total_in, &total_out));
    CHECK_EQ_U64(test, total_in, 0);
    CHECK_EQ_U64(test, total_out, 0);
    CHECK_EQ_I64(test, evidence_bench_verify_usage(&extra), EVTEST_OK);
    CHECK(test, evidence_run_tokens(evidence_bench_state(), 3, &total_in, &total_out));
    CHECK_EQ_U64(test, total_in, 40);
    CHECK_EQ_U64(test, total_out, 15);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 3, NULL, 0), 2);
}

static void t_playbook_versions_increment_per_distinct_hash(ctest_t *test) {
    work_step step;
    evidence_run_info info;
    memset(&step, 0, sizeof step);
    step.kind = 1;
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_load_playbook(1, &step, 1, evidence_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_load_playbook(1, &step, 1, evidence_bench_time_us(2)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_load_playbook(2, &step, 1, evidence_bench_time_us(3)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_start_run(10, 1, 5, evidence_bench_time_us(4)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_start_run(11, 2, 6, evidence_bench_time_us(5)), EVTEST_OK);
    CHECK(test, evidence_get_run(evidence_bench_state(), 10, &info));
    CHECK_EQ_U64(test, info.playbook_version, 1);
    CHECK(test, evidence_get_run(evidence_bench_state(), 11, &info));
    CHECK_EQ_U64(test, info.playbook_version, 2);
}

CTEST_SUITE("evidence_list_in_order",
            {"list_returns_frames_and_verifies_in_order", t_list_returns_frames_and_verifies_in_order},
            {"verify_without_tokens_keeps_zero_totals", t_verify_without_tokens_keeps_zero_totals},
            {"playbook_versions_increment_per_distinct_hash", t_playbook_versions_increment_per_distinct_hash})
