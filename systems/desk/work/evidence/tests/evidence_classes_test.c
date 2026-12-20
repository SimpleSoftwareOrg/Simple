#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/evidence/tests/evidence_bench.h"

static work_step class_steps[3];
static evidence_item class_items[4];

static void t_classes_inherited_from_step_classes_event(ctest_t *test) {
    uint8_t classes[3] = {2, 1, 2};
    evidence_bench_frame_args frame_zero = {.hash_seed = 1, .step_num = 0, .time_us = evidence_bench_time_us(10)};
    evidence_bench_frame_args frame_one = {.hash_seed = 2, .step_num = 1, .time_us = evidence_bench_time_us(11)};
    evidence_bench_frame_args frame_two = {.hash_seed = 3, .step_num = 2, .time_us = evidence_bench_time_us(12)};
    memset(class_steps, 0, sizeof class_steps);
    class_steps[0].kind = 1;
    class_steps[1].kind = 2;
    class_steps[2].kind = 3;
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_load_playbook(11, class_steps, 3, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_set_classes(11, classes, 3, evidence_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_start_run(1, 11, 22, evidence_bench_time_us(2)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame_zero), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame_one), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame_two), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 1, class_items, 4), 3);
    CHECK_EQ_U64(test, class_items[0].retention_class, 2);
    CHECK_EQ_U64(test, class_items[1].retention_class, 1);
    CHECK_EQ_U64(test, class_items[2].retention_class, 2);
}

static void t_default_classes_mark_landmark_short(ctest_t *test) {
    evidence_bench_frame_args frame_zero = {.hash_seed = 10, .step_num = 0, .time_us = evidence_bench_time_us(10)};
    evidence_bench_frame_args frame_one = {.hash_seed = 11, .step_num = 1, .time_us = evidence_bench_time_us(11)};
    evidence_bench_frame_args frame_two = {.hash_seed = 12, .step_num = 2, .time_us = evidence_bench_time_us(12)};
    memset(class_steps, 0, sizeof class_steps);
    class_steps[0].kind = 6;
    class_steps[0].flags = 4;
    class_steps[1].kind = 2;
    class_steps[1].question_code = 1;
    class_steps[2].kind = 2;
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_load_playbook(33, class_steps, 3, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_start_run(2, 33, 44, evidence_bench_time_us(2)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame_zero), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame_one), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame_two), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 2, class_items, 4), 3);
    CHECK_EQ_U64(test, class_items[0].retention_class, 2);
    CHECK_EQ_U64(test, class_items[1].retention_class, 2);
    CHECK_EQ_U64(test, class_items[2].retention_class, 1);
}

static void t_classes_set_before_playbook_load_are_kept(ctest_t *test) {
    uint8_t classes[2] = {2, 1};
    evidence_bench_frame_args frame_zero = {.hash_seed = 50, .step_num = 0, .time_us = evidence_bench_time_us(10)};
    evidence_bench_frame_args frame_one = {.hash_seed = 51, .step_num = 1, .time_us = evidence_bench_time_us(11)};
    memset(class_steps, 0, sizeof class_steps);
    class_steps[0].kind = 1;
    class_steps[1].kind = 6;
    class_steps[1].flags = 4;
    CHECK(test, evidence_bench_open());
    CHECK_EQ_I64(test, evidence_bench_set_classes(77, classes, 2, evidence_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_load_playbook(77, class_steps, 2, evidence_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_start_run(5, 77, 88, evidence_bench_time_us(2)), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame_zero), EVTEST_OK);
    CHECK_EQ_I64(test, evidence_bench_frame(&frame_one), EVTEST_OK);
    CHECK_EQ_U64(test, evidence_list_run(evidence_bench_state(), 5, class_items, 4), 2);
    CHECK_EQ_U64(test, class_items[0].retention_class, 2);
    CHECK_EQ_U64(test, class_items[1].retention_class, 1);
}

CTEST_SUITE("evidence_classes",
            {"classes_inherited_from_step_classes_event", t_classes_inherited_from_step_classes_event},
            {"default_classes_mark_landmark_short", t_default_classes_mark_landmark_short},
            {"classes_set_before_playbook_load_are_kept", t_classes_set_before_playbook_load_are_kept})
