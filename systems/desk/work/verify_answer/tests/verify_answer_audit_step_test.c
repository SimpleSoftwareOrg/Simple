#include "ctest/ctest.h"
#include "systems/desk/work/verify_answer/verify_answer.h"

verify_answer_result verify_answer_audit_make_result(uint8_t answer_code, uint16_t point_x,
                                                     uint16_t point_y, uint8_t step_id);
void verify_answer_audit_expect_accept_default(ctest_t *test, uint8_t question_id,
                                               const char *reply,
                                               const verify_answer_result *expected);
void verify_answer_audit_expect_reject(ctest_t *test, uint8_t question_id,
                                       const verify_answer_steps *steps, const char *reply);
void verify_answer_audit_expect_reject_default(ctest_t *test, uint8_t question_id, const char *reply);
void verify_answer_audit_expect_reject_table(ctest_t *test, uint8_t question_id,
                                             const char *const *replies, size_t count);

static void verify_answer_audit_step_accept(ctest_t *test, uint8_t step_id, const char *reply) {
    verify_answer_result expected = verify_answer_audit_make_result(1u, 0u, 0u, step_id);
    verify_answer_audit_expect_accept_default(test, 8u, reply, &expected);
}

static void t_verify_answer_audit_choose_next_step_accepts_default_listed_ids(ctest_t *test) {
    verify_answer_audit_step_accept(test, 1u, "{\"answer\":\"step\",\"id\":1}");
    verify_answer_audit_step_accept(test, 3u, "{\"answer\":\"step\",\"id\":3}");
    verify_answer_audit_step_accept(test, 7u, "{\"answer\":\"step\",\"id\":7}");
    verify_answer_audit_step_accept(test, 64u, "{\"answer\":\"step\",\"id\":64}");
}

static void t_verify_answer_audit_choose_next_step_refuses_unlisted_id(ctest_t *test) {
    verify_answer_audit_expect_reject_default(test, 8u, "{\"answer\":\"step\",\"id\":2}");
}

static void t_verify_answer_audit_choose_next_step_refuses_id_not_in_subset_list(ctest_t *test) {
    uint8_t ids[1] = {1u};
    verify_answer_steps steps = {.ids = ids, .count = 1u};
    verify_answer_audit_expect_reject(test, 8u, &steps, "{\"answer\":\"step\",\"id\":3}");
}

static void t_verify_answer_audit_choose_next_step_refuses_id_zero(ctest_t *test) {
    verify_answer_audit_expect_reject_default(test, 8u, "{\"answer\":\"step\",\"id\":0}");
}

static void t_verify_answer_audit_choose_next_step_refuses_id_65(ctest_t *test) {
    verify_answer_audit_expect_reject_default(test, 8u, "{\"answer\":\"step\",\"id\":65}");
}

static void t_verify_answer_audit_choose_next_step_refuses_id_over_10_digits(ctest_t *test) {
    verify_answer_audit_expect_reject_default(test, 8u,
        "{\"answer\":\"step\",\"id\":10000000000}");
}

static void t_verify_answer_audit_choose_next_step_refuses_id_past_uint32(ctest_t *test) {
    verify_answer_audit_expect_reject_default(test, 8u,
        "{\"answer\":\"step\",\"id\":4294967296}");
}

static void t_verify_answer_audit_choose_next_step_refuses_id_sign(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"step\",\"id\":-3}",
        "{\"answer\":\"step\",\"id\":-0}",
        "{\"answer\":\"step\",\"id\":+3}"
    };
    verify_answer_audit_expect_reject_table(test, 8u, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_choose_next_step_refuses_id_fraction(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"step\",\"id\":3.0}",
        "{\"answer\":\"step\",\"id\":0.0}"
    };
    verify_answer_audit_expect_reject_table(test, 8u, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_choose_next_step_refuses_id_exponent(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"step\",\"id\":3E0}",
        "{\"answer\":\"step\",\"id\":1e0}"
    };
    verify_answer_audit_expect_reject_table(test, 8u, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_choose_next_step_refuses_id_leading_zero(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"step\",\"id\":01}",
        "{\"answer\":\"step\",\"id\":007}"
    };
    verify_answer_audit_expect_reject_table(test, 8u, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_choose_next_step_refuses_missing_id(ctest_t *test) {
    verify_answer_audit_expect_reject_default(test, 8u, "{\"answer\":\"step\"}");
}

static void t_verify_answer_audit_choose_next_step_refuses_duplicated_id(ctest_t *test) {
    verify_answer_audit_expect_reject_default(test, 8u,
        "{\"answer\":\"step\",\"id\":1,\"id\":3}");
}

static void t_verify_answer_audit_choose_next_step_refuses_extra_key(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"step\",\"id\":1,\"extra\":1}",
        "{\"answer\":\"step\",\"id\":1,\"x\":1}",
        "{\"answer\":\"step\",\"id\":1,\"y\":1}"
    };
    verify_answer_audit_expect_reject_table(test, 8u, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_choose_next_step_refuses_wrong_id_type(ctest_t *test) {
    static const char *const replies[] = {
        "{\"answer\":\"step\",\"id\":\"3\"}",
        "{\"answer\":\"step\",\"id\":true}",
        "{\"answer\":\"step\",\"id\":null}",
        "{\"answer\":\"step\",\"id\":[]}",
        "{\"answer\":\"step\",\"id\":{}}"
    };
    verify_answer_audit_expect_reject_table(test, 8u, replies,
                                            sizeof replies / sizeof replies[0]);
}

static void t_verify_answer_audit_choose_next_step_refuses_null_steps_list(ctest_t *test) {
    verify_answer_audit_expect_reject(test, 8u, NULL, "{\"answer\":\"step\",\"id\":1}");
}

static void t_verify_answer_audit_choose_next_step_refuses_null_ids_list(ctest_t *test) {
    verify_answer_steps steps = {.ids = NULL, .count = 3u};
    verify_answer_audit_expect_reject(test, 8u, &steps, "{\"answer\":\"step\",\"id\":1}");
}

static void t_verify_answer_audit_choose_next_step_refuses_empty_step_list(ctest_t *test) {
    uint8_t ids[1] = {1u};
    verify_answer_steps steps = {.ids = ids, .count = 0u};
    verify_answer_audit_expect_reject(test, 8u, &steps, "{\"answer\":\"step\",\"id\":1}");
}

static void t_verify_answer_audit_choose_next_step_refuses_step_list_over_64(ctest_t *test) {
    uint8_t ids[65] = {0};
    verify_answer_steps steps = {.ids = ids, .count = 65u};
    verify_answer_audit_expect_reject(test, 8u, &steps, "{\"answer\":\"step\",\"id\":1}");
}

CTEST_SUITE("verify_answer_audit_step",
    {"choose_next_step_accepts_default_listed_ids", t_verify_answer_audit_choose_next_step_accepts_default_listed_ids},
    {"choose_next_step_refuses_unlisted_id", t_verify_answer_audit_choose_next_step_refuses_unlisted_id},
    {"choose_next_step_refuses_id_not_in_subset_list", t_verify_answer_audit_choose_next_step_refuses_id_not_in_subset_list},
    {"choose_next_step_refuses_id_zero", t_verify_answer_audit_choose_next_step_refuses_id_zero},
    {"choose_next_step_refuses_id_65", t_verify_answer_audit_choose_next_step_refuses_id_65},
    {"choose_next_step_refuses_id_over_10_digits", t_verify_answer_audit_choose_next_step_refuses_id_over_10_digits},
    {"choose_next_step_refuses_id_past_uint32", t_verify_answer_audit_choose_next_step_refuses_id_past_uint32},
    {"choose_next_step_refuses_id_sign", t_verify_answer_audit_choose_next_step_refuses_id_sign},
    {"choose_next_step_refuses_id_fraction", t_verify_answer_audit_choose_next_step_refuses_id_fraction},
    {"choose_next_step_refuses_id_exponent", t_verify_answer_audit_choose_next_step_refuses_id_exponent},
    {"choose_next_step_refuses_id_leading_zero", t_verify_answer_audit_choose_next_step_refuses_id_leading_zero},
    {"choose_next_step_refuses_missing_id", t_verify_answer_audit_choose_next_step_refuses_missing_id},
    {"choose_next_step_refuses_duplicated_id", t_verify_answer_audit_choose_next_step_refuses_duplicated_id},
    {"choose_next_step_refuses_extra_key", t_verify_answer_audit_choose_next_step_refuses_extra_key},
    {"choose_next_step_refuses_wrong_id_type", t_verify_answer_audit_choose_next_step_refuses_wrong_id_type},
    {"choose_next_step_refuses_null_steps_list", t_verify_answer_audit_choose_next_step_refuses_null_steps_list},
    {"choose_next_step_refuses_null_ids_list", t_verify_answer_audit_choose_next_step_refuses_null_ids_list},
    {"choose_next_step_refuses_empty_step_list", t_verify_answer_audit_choose_next_step_refuses_empty_step_list},
    {"choose_next_step_refuses_step_list_over_64", t_verify_answer_audit_choose_next_step_refuses_step_list_over_64})
