#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run_rules/run_rules.h"

static void t_run_rules_limits_and_sizes_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_STEPS_MAX, 64);
    CHECK_EQ_U64(test, WORK_STEP_BYTES, 120);
    CHECK_EQ_U64(test, WORK_PLAYBOOK_TAIL_MAX, 7680);
    CHECK_EQ_U64(test, WORK_STEP_MODS_TAIL_MAX, 64);
    CHECK_EQ_U64(test, WORK_NAME_BYTES, 32);
    CHECK_EQ_U64(test, WORK_MEDIA_DIR_MAX, 128);
    CHECK_EQ_U64(test, WORK_CONTENT_TEXT_FIELDS_MAX, 9);
    CHECK_EQ_U64(test, WORK_TYPED_FIELDS_MAX, 12);
    CHECK_EQ_U64(test, WORK_STEP_MAX, 6);
    CHECK_EQ_U64(test, WORK_QID_MAX, 8);
}

static void t_run_rules_step_kind_closed_range(ctest_t *test) {
    CHECK_EQ_U64(test, run_step_kind_ok(0), 0);
    CHECK_EQ_U64(test, run_step_kind_ok(1), 1);
    CHECK_EQ_U64(test, run_step_kind_ok(2), 1);
    CHECK_EQ_U64(test, run_step_kind_ok(3), 1);
    CHECK_EQ_U64(test, run_step_kind_ok(4), 1);
    CHECK_EQ_U64(test, run_step_kind_ok(5), 1);
    CHECK_EQ_U64(test, run_step_kind_ok(6), 1);
    CHECK_EQ_U64(test, run_step_kind_ok(7), 0);
    CHECK_EQ_U64(test, run_step_kind_ok(255), 0);
}

static void t_run_rules_effective_step_cap_clamps(ctest_t *test) {
    CHECK_EQ_U64(test, run_effective_step_cap(0), 64);
    CHECK_EQ_U64(test, run_effective_step_cap(1), 1);
    CHECK_EQ_U64(test, run_effective_step_cap(63), 63);
    CHECK_EQ_U64(test, run_effective_step_cap(64), 64);
    CHECK_EQ_U64(test, run_effective_step_cap(65), 64);
    CHECK_EQ_U64(test, run_effective_step_cap(100), 64);
    CHECK_EQ_U64(test, run_effective_step_cap(4294967295u), 64);
}

static void t_run_rules_add_ticks_saturates(ctest_t *test) {
    CHECK_EQ_U64(test, run_add_ticks_sat(0, 0), 0);
    CHECK_EQ_U64(test, run_add_ticks_sat(0, 1), 1);
    CHECK_EQ_U64(test, run_add_ticks_sat(1, 2), 3);
    CHECK_EQ_U64(test, run_add_ticks_sat(0, 4294967295u), 4294967295u);
    CHECK_EQ_U64(test, run_add_ticks_sat(4294967295u, 0), 4294967295u);
    CHECK_EQ_U64(test, run_add_ticks_sat(4294967295u, 1), 4294967295u);
    CHECK_EQ_U64(test, run_add_ticks_sat(4294967294u, 1), 4294967295u);
    CHECK_EQ_U64(test, run_add_ticks_sat(4294967294u, 2), 4294967295u);
    CHECK_EQ_U64(test, run_add_ticks_sat(4294967200u, 95), 4294967295u);
    CHECK_EQ_U64(test, run_add_ticks_sat(4294967200u, 96), 4294967295u);
}

static void t_run_rules_clock_delta_fresh_and_missed(ctest_t *test) {
    CHECK_EQ_U64(test, run_clock_delta(1, 0), 1);
    CHECK_EQ_U64(test, run_clock_delta(255, 4294967295u), 1);
    CHECK_EQ_U64(test, run_clock_delta(0, 0), 1);
    CHECK_EQ_U64(test, run_clock_delta(0, 1), 2);
    CHECK_EQ_U64(test, run_clock_delta(0, 4294967294u), 4294967295u);
    CHECK_EQ_U64(test, run_clock_delta(0, 4294967295u), 4294967295u);
}

static void t_run_rules_step_question_explicit_codes(ctest_t *test) {
    work_step step = {0};
    for (uint8_t code = 1u; code <= 8u; code++) {
        step.question_code = code;
        CHECK_EQ_U64(test, run_step_question(&step), code);
    }
    step.question_code = 2u;
    step.flags = WORK_STEP_FLAG_SUBMIT;
    CHECK_EQ_U64(test, run_step_question(&step), 2);
}

static void t_run_rules_step_question_flag_fallbacks(ctest_t *test) {
    work_step step = {0};
    CHECK_EQ_U64(test, run_step_question(&step), 3);
    step.flags = WORK_STEP_FLAG_LANDMARK;
    CHECK_EQ_U64(test, run_step_question(&step), 1);
    step.flags = WORK_STEP_FLAG_PREVIEW;
    CHECK_EQ_U64(test, run_step_question(&step), 5);
    step.flags = WORK_STEP_FLAG_SUBMIT;
    CHECK_EQ_U64(test, run_step_question(&step), 6);
    step.flags = WORK_STEP_FLAG_LANDMARK | WORK_STEP_FLAG_PREVIEW;
    CHECK_EQ_U64(test, run_step_question(&step), 1);
    step.flags = WORK_STEP_FLAG_PREVIEW | WORK_STEP_FLAG_SUBMIT;
    CHECK_EQ_U64(test, run_step_question(&step), 5);
    step.flags = 0u;
    step.question_code = 9u;
    CHECK_EQ_U64(test, run_step_question(&step), 3);
    step.question_code = 255u;
    step.flags = WORK_STEP_FLAG_SUBMIT;
    CHECK_EQ_U64(test, run_step_question(&step), 6);
}

static void t_run_rules_stop_for_qid_classes(ctest_t *test) {
    CHECK_EQ_U64(test, run_stop_for_qid(0), 2);
    CHECK_EQ_U64(test, run_stop_for_qid(1), 1);
    CHECK_EQ_U64(test, run_stop_for_qid(2), 2);
    CHECK_EQ_U64(test, run_stop_for_qid(3), 2);
    CHECK_EQ_U64(test, run_stop_for_qid(4), 2);
    CHECK_EQ_U64(test, run_stop_for_qid(5), 3);
    CHECK_EQ_U64(test, run_stop_for_qid(6), 7);
    CHECK_EQ_U64(test, run_stop_for_qid(7), 2);
    CHECK_EQ_U64(test, run_stop_for_qid(8), 2);
    CHECK_EQ_U64(test, run_stop_for_qid(9), 2);
    CHECK_EQ_U64(test, run_stop_for_qid(255), 2);
}

static void t_run_rules_answer_unavailable_classes(ctest_t *test) {
    CHECK_EQ_U64(test, run_answer_is_unavailable(0), 1);
    CHECK_EQ_U64(test, run_answer_is_unavailable(1), 0);
    CHECK_EQ_U64(test, run_answer_is_unavailable(2), 0);
    CHECK_EQ_U64(test, run_answer_is_unavailable(3), 0);
    CHECK_EQ_U64(test, run_answer_is_unavailable(4), 0);
    CHECK_EQ_U64(test, run_answer_is_unavailable(5), 0);
    CHECK_EQ_U64(test, run_answer_is_unavailable(6), 0);
    CHECK_EQ_U64(test, run_answer_is_unavailable(7), 1);
    CHECK_EQ_U64(test, run_answer_is_unavailable(8), 1);
    CHECK_EQ_U64(test, run_answer_is_unavailable(9), 0);
    CHECK_EQ_U64(test, run_answer_is_unavailable(10), 1);
    CHECK_EQ_U64(test, run_answer_is_unavailable(255), 1);
}

static void t_run_rules_answer_negative_classes(ctest_t *test) {
    CHECK_EQ_U64(test, run_answer_is_negative(0), 0);
    CHECK_EQ_U64(test, run_answer_is_negative(1), 0);
    CHECK_EQ_U64(test, run_answer_is_negative(2), 1);
    CHECK_EQ_U64(test, run_answer_is_negative(3), 0);
    CHECK_EQ_U64(test, run_answer_is_negative(4), 0);
    CHECK_EQ_U64(test, run_answer_is_negative(5), 1);
    CHECK_EQ_U64(test, run_answer_is_negative(6), 1);
    CHECK_EQ_U64(test, run_answer_is_negative(7), 0);
    CHECK_EQ_U64(test, run_answer_is_negative(8), 0);
    CHECK_EQ_U64(test, run_answer_is_negative(9), 0);
    CHECK_EQ_U64(test, run_answer_is_negative(10), 0);
    CHECK_EQ_U64(test, run_answer_is_negative(255), 0);
}

CTEST_SUITE("run_rules_values",
            {"limits_and_sizes_are_pinned", t_run_rules_limits_and_sizes_pinned},
            {"step_kind_closed_range", t_run_rules_step_kind_closed_range},
            {"effective_step_cap_clamps", t_run_rules_effective_step_cap_clamps},
            {"add_ticks_saturates_at_uint32_limit", t_run_rules_add_ticks_saturates},
            {"clock_delta_fresh_and_missed", t_run_rules_clock_delta_fresh_and_missed},
            {"step_question_explicit_codes", t_run_rules_step_question_explicit_codes},
            {"step_question_flag_fallbacks", t_run_rules_step_question_flag_fallbacks},
            {"stop_for_qid_classes_by_value", t_run_rules_stop_for_qid_classes},
            {"answer_unavailable_classes_by_value", t_run_rules_answer_unavailable_classes},
            {"answer_negative_classes_by_value", t_run_rules_answer_negative_classes})
