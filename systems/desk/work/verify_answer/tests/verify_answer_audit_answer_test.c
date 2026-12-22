#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/verify_answer/verify_answer.h"

verify_answer_result verify_answer_audit_make_result(uint8_t answer_code, uint16_t point_x,
                                                     uint16_t point_y, uint8_t step_id);
void verify_answer_audit_expect_accept_default(ctest_t *test, uint8_t question_id,
                                               const char *reply,
                                               const verify_answer_result *expected);
void verify_answer_audit_expect_reject_default(ctest_t *test, uint8_t question_id, const char *reply);
void verify_answer_audit_expect_reject_table(ctest_t *test, uint8_t question_id,
                                             const char *const *replies, size_t count);

static void verify_answer_audit_answer_build(char *buffer, const char *value) {
    static const char prefix[] = "{\"answer\":\"";
    static const char suffix[] = "\"}";
    size_t prefix_len = sizeof prefix - 1u;
    size_t value_len = strlen(value);
    memcpy(buffer, prefix, prefix_len);
    memcpy(buffer + prefix_len, value, value_len);
    memcpy(buffer + prefix_len + value_len, suffix, sizeof suffix);
}

static void verify_answer_audit_answer_expect_others(ctest_t *test, uint8_t question_id,
                                                     const char *const *values, size_t count) {
    char reply[64];
    for (size_t index = 0u; index < count; index++) {
        verify_answer_audit_answer_build(reply, values[index]);
        verify_answer_audit_expect_reject_default(test, question_id, reply);
    }
}

static void verify_answer_audit_answer_others_yes_no(ctest_t *test) {
    static const char *const values[] = {"point", "present", "absent", "ambiguous", "step"};
    static const uint8_t question_ids[] = {1u, 2u, 3u, 5u, 6u};
    for (size_t index = 0u; index < sizeof question_ids / sizeof question_ids[0]; index++) {
        verify_answer_audit_answer_expect_others(test, question_ids[index], values,
                                                 sizeof values / sizeof values[0]);
    }
}

static void verify_answer_audit_answer_others_locate(ctest_t *test) {
    static const char *const values[] = {"yes", "no", "present", "absent", "ambiguous", "step"};
    verify_answer_audit_answer_expect_others(test, 4u, values, sizeof values / sizeof values[0]);
}

static void verify_answer_audit_answer_others_readback(ctest_t *test) {
    static const char *const values[] = {"yes", "no", "point", "step"};
    verify_answer_audit_answer_expect_others(test, 7u, values, sizeof values / sizeof values[0]);
}

static void verify_answer_audit_answer_others_step(ctest_t *test) {
    static const char *const values[] = {"yes", "no", "point", "present", "absent", "ambiguous"};
    verify_answer_audit_answer_expect_others(test, 8u, values, sizeof values / sizeof values[0]);
}

static void verify_answer_audit_answer_yes_no_question(ctest_t *test, uint8_t question_id) {
    verify_answer_result yes_result = verify_answer_audit_make_result(1u, 0u, 0u, 0u);
    verify_answer_result no_result = verify_answer_audit_make_result(2u, 0u, 0u, 0u);
    verify_answer_audit_expect_accept_default(test, question_id, "{\"answer\":\"yes\"}", &yes_result);
    verify_answer_audit_expect_accept_default(test, question_id, "{\"answer\":\"no\"}", &no_result);
}

static void verify_answer_audit_answer_wrong_types(ctest_t *test, uint8_t question_id) {
    static const char *const replies[] = {
        "{\"answer\":true}",
        "{\"answer\":7}",
        "{\"answer\":null}",
        "{\"answer\":[\"yes\"]}",
        "{\"answer\":{\"yes\":1}}"
    };
    verify_answer_audit_expect_reject_table(test, question_id, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_yes_no_questions_accept_allowed_answers(ctest_t *test) {
    static const uint8_t question_ids[] = {1u, 2u, 3u, 5u, 6u};
    for (size_t index = 0u; index < sizeof question_ids / sizeof question_ids[0]; index++) {
        verify_answer_audit_answer_yes_no_question(test, question_ids[index]);
    }
}

static void t_verify_answer_audit_locate_control_accepts_point_answer(ctest_t *test) {
    verify_answer_result expected = verify_answer_audit_make_result(3u, 12u, 700u, 0u);
    verify_answer_audit_expect_accept_default(test, 4u,
        "{\"answer\":\"point\",\"x\":12,\"y\":700}", &expected);
}

static void t_verify_answer_audit_readback_outcome_accepts_allowed_answers(ctest_t *test) {
    verify_answer_result present_result = verify_answer_audit_make_result(4u, 0u, 0u, 0u);
    verify_answer_result absent_result = verify_answer_audit_make_result(5u, 0u, 0u, 0u);
    verify_answer_result ambiguous_result = verify_answer_audit_make_result(6u, 0u, 0u, 0u);
    verify_answer_audit_expect_accept_default(test, 7u, "{\"answer\":\"present\"}", &present_result);
    verify_answer_audit_expect_accept_default(test, 7u, "{\"answer\":\"absent\"}", &absent_result);
    verify_answer_audit_expect_accept_default(test, 7u, "{\"answer\":\"ambiguous\"}", &ambiguous_result);
}

static void t_verify_answer_audit_choose_next_step_accepts_step_answer(ctest_t *test) {
    verify_answer_result expected = verify_answer_audit_make_result(1u, 0u, 0u, 3u);
    verify_answer_audit_expect_accept_default(test, 8u, "{\"answer\":\"step\",\"id\":3}", &expected);
}

static void t_verify_answer_audit_answer_of_another_yes_no_question_is_refused(ctest_t *test) {
    verify_answer_audit_answer_others_yes_no(test);
}

static void t_verify_answer_audit_answer_of_another_locate_question_is_refused(ctest_t *test) {
    verify_answer_audit_answer_others_locate(test);
}

static void t_verify_answer_audit_answer_of_another_readback_question_is_refused(ctest_t *test) {
    verify_answer_audit_answer_others_readback(test);
}

static void t_verify_answer_audit_answer_of_another_step_question_is_refused(ctest_t *test) {
    verify_answer_audit_answer_others_step(test);
}

static void t_verify_answer_audit_unknown_answer_is_refused_for_every_question(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"maybe\"}",
        "{\"answer\":\"YES\"}",
        "{\"answer\":\"\"}"
    };
    for (uint8_t question_id = 1u; question_id <= 8u; question_id++) {
        verify_answer_audit_expect_reject_table(test, question_id, replies,
                                                sizeof replies / sizeof replies[0]);
    }
}

static void t_verify_answer_audit_missing_answer_key_is_refused_for_every_question(ctest_t *test) {
    static const char *const replies[] = {
        "{}",
        "{}",
        "{}",
        "{\"x\":12,\"y\":700}",
        "{}",
        "{}",
        "{}",
        "{\"id\":3}"
    };
    for (size_t index = 0u; index < sizeof replies / sizeof replies[0]; index++) {
        verify_answer_audit_expect_reject_default(test, (uint8_t)(index + 1u), replies[index]);
    }
}

static void t_verify_answer_audit_duplicated_answer_key_is_refused_for_every_question(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"yes\",\"answer\":\"yes\"}",
        "{\"answer\":\"yes\",\"answer\":\"yes\"}",
        "{\"answer\":\"yes\",\"answer\":\"yes\"}",
        "{\"answer\":\"point\",\"answer\":\"point\",\"x\":1,\"y\":2}",
        "{\"answer\":\"yes\",\"answer\":\"yes\"}",
        "{\"answer\":\"yes\",\"answer\":\"yes\"}",
        "{\"answer\":\"present\",\"answer\":\"present\"}",
        "{\"answer\":\"step\",\"answer\":\"step\",\"id\":1}"
    };
    for (size_t index = 0u; index < sizeof replies / sizeof replies[0]; index++) {
        verify_answer_audit_expect_reject_default(test, (uint8_t)(index + 1u), replies[index]);
    }
}

static void t_verify_answer_audit_extra_key_is_refused_for_every_question(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"yes\",\"extra\":1}",
        "{\"answer\":\"yes\",\"extra\":1}",
        "{\"answer\":\"yes\",\"extra\":1}",
        "{\"answer\":\"point\",\"x\":1,\"y\":2,\"extra\":1}",
        "{\"answer\":\"yes\",\"extra\":1}",
        "{\"answer\":\"yes\",\"extra\":1}",
        "{\"answer\":\"present\",\"extra\":1}",
        "{\"answer\":\"step\",\"id\":1,\"extra\":1}"
    };
    for (size_t index = 0u; index < sizeof replies / sizeof replies[0]; index++) {
        verify_answer_audit_expect_reject_default(test, (uint8_t)(index + 1u), replies[index]);
    }
}

static void t_verify_answer_audit_extra_key_of_another_question_is_refused(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"yes\",\"x\":1}",
        "{\"answer\":\"yes\",\"y\":1}",
        "{\"answer\":\"yes\",\"id\":1}",
        "{\"answer\":\"point\",\"x\":1,\"y\":2,\"id\":3}",
        "{\"answer\":\"yes\",\"id\":1}",
        "{\"answer\":\"yes\",\"x\":1}",
        "{\"answer\":\"present\",\"id\":1}",
        "{\"answer\":\"step\",\"id\":1,\"x\":1}"
    };
    for (size_t index = 0u; index < sizeof replies / sizeof replies[0]; index++) {
        verify_answer_audit_expect_reject_default(test, (uint8_t)(index + 1u), replies[index]);
    }
}

static void t_verify_answer_audit_answer_value_wrong_type_is_refused(ctest_t *test) {
    for (uint8_t question_id = 1u; question_id <= 8u; question_id++) {
        verify_answer_audit_answer_wrong_types(test, question_id);
    }
}

static void t_verify_answer_audit_escaped_key_and_value_are_accepted(ctest_t *test) {
    verify_answer_result expected = verify_answer_audit_make_result(1u, 0u, 0u, 0u);
    verify_answer_audit_expect_accept_default(test, 1u, "{\"\\u0061nswer\":\"yes\"}", &expected);
    verify_answer_audit_expect_accept_default(test, 1u, "{\"answer\":\"\\u0079es\"}", &expected);
}

CTEST_SUITE("verify_answer_audit_answer",
    {"yes_no_questions_accept_allowed_answers", t_verify_answer_audit_yes_no_questions_accept_allowed_answers},
    {"locate_control_accepts_point_answer", t_verify_answer_audit_locate_control_accepts_point_answer},
    {"readback_outcome_accepts_allowed_answers", t_verify_answer_audit_readback_outcome_accepts_allowed_answers},
    {"choose_next_step_accepts_step_answer", t_verify_answer_audit_choose_next_step_accepts_step_answer},
    {"answer_of_another_yes_no_question_is_refused", t_verify_answer_audit_answer_of_another_yes_no_question_is_refused},
    {"answer_of_another_locate_question_is_refused", t_verify_answer_audit_answer_of_another_locate_question_is_refused},
    {"answer_of_another_readback_question_is_refused", t_verify_answer_audit_answer_of_another_readback_question_is_refused},
    {"answer_of_another_step_question_is_refused", t_verify_answer_audit_answer_of_another_step_question_is_refused},
    {"unknown_answer_is_refused_for_every_question", t_verify_answer_audit_unknown_answer_is_refused_for_every_question},
    {"missing_answer_key_is_refused_for_every_question", t_verify_answer_audit_missing_answer_key_is_refused_for_every_question},
    {"duplicated_answer_key_is_refused_for_every_question", t_verify_answer_audit_duplicated_answer_key_is_refused_for_every_question},
    {"extra_key_is_refused_for_every_question", t_verify_answer_audit_extra_key_is_refused_for_every_question},
    {"extra_key_of_another_question_is_refused", t_verify_answer_audit_extra_key_of_another_question_is_refused},
    {"answer_value_wrong_type_is_refused", t_verify_answer_audit_answer_value_wrong_type_is_refused},
    {"escaped_key_and_value_are_accepted", t_verify_answer_audit_escaped_key_and_value_are_accepted})
