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

static void t_verify_answer_audit_locate_control_accepts_frame_boundaries(ctest_t *test) {
    verify_answer_result top_left = verify_answer_audit_make_result(3u, 0u, 0u, 0u);
    verify_answer_result bottom_right = verify_answer_audit_make_result(3u, 1279u, 799u, 0u);
    verify_answer_audit_expect_accept_default(test, 4u,
        "{\"answer\":\"point\",\"x\":0,\"y\":0}", &top_left);
    verify_answer_audit_expect_accept_default(test, 4u,
        "{\"answer\":\"point\",\"x\":1279,\"y\":799}", &bottom_right);
}

static void t_verify_answer_audit_locate_control_refuses_x_1280(ctest_t *test) {
    verify_answer_audit_expect_reject_default(test, 4u,
        "{\"answer\":\"point\",\"x\":1280,\"y\":0}");
}

static void t_verify_answer_audit_locate_control_refuses_y_800(ctest_t *test) {
    verify_answer_audit_expect_reject_default(test, 4u,
        "{\"answer\":\"point\",\"x\":0,\"y\":800}");
}

static void t_verify_answer_audit_locate_control_refuses_missing_x(ctest_t *test) {
    verify_answer_audit_expect_reject_default(test, 4u,
        "{\"answer\":\"point\",\"y\":700}");
}

static void t_verify_answer_audit_locate_control_refuses_missing_y(ctest_t *test) {
    verify_answer_audit_expect_reject_default(test, 4u,
        "{\"answer\":\"point\",\"x\":12}");
}

static void t_verify_answer_audit_locate_control_refuses_missing_both_coordinates(ctest_t *test) {
    verify_answer_audit_expect_reject_default(test, 4u, "{\"answer\":\"point\"}");
}

static void t_verify_answer_audit_locate_control_refuses_duplicated_x(ctest_t *test) {
    verify_answer_audit_expect_reject_default(test, 4u,
        "{\"answer\":\"point\",\"x\":1,\"x\":2,\"y\":3}");
}

static void t_verify_answer_audit_locate_control_refuses_duplicated_y(ctest_t *test) {
    verify_answer_audit_expect_reject_default(test, 4u,
        "{\"answer\":\"point\",\"x\":1,\"y\":2,\"y\":3}");
}

static void t_verify_answer_audit_locate_control_refuses_sign(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"point\",\"x\":-1,\"y\":0}",
        "{\"answer\":\"point\",\"x\":0,\"y\":-1}",
        "{\"answer\":\"point\",\"x\":-0,\"y\":0}",
        "{\"answer\":\"point\",\"x\":+1,\"y\":0}",
        "{\"answer\":\"point\",\"x\":0,\"y\":+1}"
    };
    verify_answer_audit_expect_reject_table(test, 4u, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_locate_control_refuses_fraction(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"point\",\"x\":12.5,\"y\":0}",
        "{\"answer\":\"point\",\"x\":0,\"y\":12.5}",
        "{\"answer\":\"point\",\"x\":1.0,\"y\":0}",
        "{\"answer\":\"point\",\"x\":0,\"y\":0.0}"
    };
    verify_answer_audit_expect_reject_table(test, 4u, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_locate_control_refuses_exponent(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"point\",\"x\":1e2,\"y\":0}",
        "{\"answer\":\"point\",\"x\":0,\"y\":7E2}",
        "{\"answer\":\"point\",\"x\":1E0,\"y\":0}",
        "{\"answer\":\"point\",\"x\":0,\"y\":1e0}"
    };
    verify_answer_audit_expect_reject_table(test, 4u, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_locate_control_refuses_leading_zero(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"point\",\"x\":01,\"y\":0}",
        "{\"answer\":\"point\",\"x\":0,\"y\":00}",
        "{\"answer\":\"point\",\"x\":012,\"y\":0}"
    };
    verify_answer_audit_expect_reject_table(test, 4u, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_locate_control_refuses_number_past_uint32(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"point\",\"x\":4294967296,\"y\":0}",
        "{\"answer\":\"point\",\"x\":0,\"y\":4294967296}",
        "{\"answer\":\"point\",\"x\":9999999999,\"y\":0}"
    };
    verify_answer_audit_expect_reject_table(test, 4u, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_locate_control_refuses_coordinate_over_10_digits(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"point\",\"x\":10000000000,\"y\":0}",
        "{\"answer\":\"point\",\"x\":0,\"y\":12345678901}"
    };
    verify_answer_audit_expect_reject_table(test, 4u, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_locate_control_refuses_number_over_scratch(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"point\",\"x\":111111111111111111111111111111111111,\"y\":0}",
        "{\"answer\":\"point\",\"x\":0,\"y\":111111111111111111111111111111111111}"
    };
    verify_answer_audit_expect_reject_table(test, 4u, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_locate_control_refuses_wrong_value_type(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"point\",\"x\":\"12\",\"y\":0}",
        "{\"answer\":\"point\",\"x\":true,\"y\":0}",
        "{\"answer\":\"point\",\"x\":null,\"y\":0}",
        "{\"answer\":\"point\",\"x\":[],\"y\":0}",
        "{\"answer\":\"point\",\"x\":{},\"y\":0}",
        "{\"answer\":\"point\",\"x\":0,\"y\":\"12\"}",
        "{\"answer\":\"point\",\"x\":0,\"y\":false}"
    };
    verify_answer_audit_expect_reject_table(test, 4u, replies,
                                            sizeof replies / sizeof replies[0]);
}

CTEST_SUITE("verify_answer_audit_point",
    {"locate_control_accepts_frame_boundaries", t_verify_answer_audit_locate_control_accepts_frame_boundaries},
    {"locate_control_refuses_x_1280", t_verify_answer_audit_locate_control_refuses_x_1280},
    {"locate_control_refuses_y_800", t_verify_answer_audit_locate_control_refuses_y_800},
    {"locate_control_refuses_missing_x", t_verify_answer_audit_locate_control_refuses_missing_x},
    {"locate_control_refuses_missing_y", t_verify_answer_audit_locate_control_refuses_missing_y},
    {"locate_control_refuses_missing_both_coordinates", t_verify_answer_audit_locate_control_refuses_missing_both_coordinates},
    {"locate_control_refuses_duplicated_x", t_verify_answer_audit_locate_control_refuses_duplicated_x},
    {"locate_control_refuses_duplicated_y", t_verify_answer_audit_locate_control_refuses_duplicated_y},
    {"locate_control_refuses_sign", t_verify_answer_audit_locate_control_refuses_sign},
    {"locate_control_refuses_fraction", t_verify_answer_audit_locate_control_refuses_fraction},
    {"locate_control_refuses_exponent", t_verify_answer_audit_locate_control_refuses_exponent},
    {"locate_control_refuses_leading_zero", t_verify_answer_audit_locate_control_refuses_leading_zero},
    {"locate_control_refuses_number_past_uint32", t_verify_answer_audit_locate_control_refuses_number_past_uint32},
    {"locate_control_refuses_coordinate_over_10_digits", t_verify_answer_audit_locate_control_refuses_coordinate_over_10_digits},
    {"locate_control_refuses_number_over_scratch", t_verify_answer_audit_locate_control_refuses_number_over_scratch},
    {"locate_control_refuses_wrong_value_type", t_verify_answer_audit_locate_control_refuses_wrong_value_type})
