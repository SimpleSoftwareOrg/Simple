#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_answer/reviews_answer.h"

static reviews_answer_work reviews_answer_audit_step_work;

static void reviews_answer_audit_step_reset(void) {
    memset(&reviews_answer_audit_step_work, 0, sizeof reviews_answer_audit_step_work);
}

static bool reviews_answer_audit_step_open(const char *body) {
    reviews_answer_audit_step_reset();
    return reviews_answer_reader_open(&reviews_answer_audit_step_work.reader, core_str_from_cstr(body));
}

static void reviews_answer_audit_step_handle_key_reviews_refusals(ctest_t *test) {
    jpull_tok_t reviews_key = {.kind = JP_KEY, .text = core_str_from_cstr("reviews")};
    CHECK(test, reviews_answer_audit_step_open("5"));
    CHECK(test, !reviews_answer_parse_handle_root_key(&reviews_answer_audit_step_work, &reviews_key,
                                                       core_str_from_cstr("5")));
    CHECK_EQ_U64(test, reviews_answer_audit_step_work.sum.has_reviews, 0);
    CHECK(test, reviews_answer_audit_step_open("[1]"));
    CHECK(test, !reviews_answer_parse_handle_root_key(&reviews_answer_audit_step_work, &reviews_key,
                                                       core_str_from_cstr("[1]")));
    CHECK_EQ_U64(test, reviews_answer_audit_step_work.sum.has_reviews, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_step_work.sum.reviews, 0);
}

static void reviews_answer_audit_step_handle_key_error_refusals(ctest_t *test) {
    jpull_tok_t error_key = {.kind = JP_KEY, .text = core_str_from_cstr("error")};
    CHECK(test, reviews_answer_audit_step_open("5"));
    CHECK(test, !reviews_answer_parse_handle_root_key(&reviews_answer_audit_step_work, &error_key,
                                                       core_str_from_cstr("5")));
    CHECK_EQ_U64(test, reviews_answer_audit_step_work.sum.has_error, 0);
    CHECK(test, reviews_answer_audit_step_open("{\"code\":600}"));
    CHECK(test, !reviews_answer_parse_handle_root_key(&reviews_answer_audit_step_work, &error_key,
                                                       core_str_from_cstr("{\"code\":600}")));
    CHECK_EQ_U64(test, reviews_answer_audit_step_work.sum.has_error, 1);
    CHECK_EQ_U64(test, reviews_answer_audit_step_work.sum.error_code, 0);
}

static void reviews_answer_audit_step_handle_key_scalar_refusal(ctest_t *test) {
    jpull_tok_t rating_key = {.kind = JP_KEY, .text = core_str_from_cstr("averageRating")};
    CHECK(test, reviews_answer_audit_step_open("5.1"));
    CHECK(test, !reviews_answer_parse_handle_root_key(&reviews_answer_audit_step_work, &rating_key,
                                                       core_str_from_cstr("5.1")));
    CHECK_EQ_U64(test, reviews_answer_audit_step_work.sum.has_rating, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_step_work.sum.average_milli, 0);
}

static void reviews_answer_audit_step_begin_null_and_empty_refused(ctest_t *test) {
    core_str_t body = core_str_from_cstr("{}");
    reviews_answer_audit_step_reset();
    CHECK(test, !reviews_answer_parse_begin(&reviews_answer_audit_step_work, (core_str_t){NULL, 3}));
    CHECK_EQ_U64(test, reviews_answer_parse_step(&reviews_answer_audit_step_work, body), 0);
    CHECK_EQ_U64(test, reviews_answer_parse_step(&reviews_answer_audit_step_work, body), 0);
    CHECK(test, !reviews_answer_parse_begin(&reviews_answer_audit_step_work, (core_str_t){"", 0}));
    CHECK_EQ_U64(test, reviews_answer_parse_step(&reviews_answer_audit_step_work, body), 0);
    CHECK_EQ_U64(test, reviews_answer_audit_step_work.sum.reviews, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_step_work.sum.accepted, 0);
}

static void reviews_answer_audit_step_begin_non_object_refused(ctest_t *test) {
    static const char *const bodies[] = {"[]", "5", "\"x\"", "true", "null"};
    for (size_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        reviews_answer_audit_step_reset();
        CHECK(test, !reviews_answer_parse_begin(&reviews_answer_audit_step_work,
                                                core_str_from_cstr(bodies[index])));
        CHECK_EQ_U64(test, reviews_answer_parse_step(&reviews_answer_audit_step_work,
                                                     core_str_from_cstr(bodies[index])), 0);
        CHECK_EQ_U64(test, reviews_answer_audit_step_work.sum.reviews, 0);
        CHECK_EQ_U64(test, reviews_answer_audit_step_work.sum.accepted, 0);
    }
}

static void reviews_answer_audit_step_begin_truncated_object_refused(ctest_t *test) {
    core_str_t body = core_str_from_cstr("{");
    reviews_answer_audit_step_reset();
    CHECK(test, reviews_answer_parse_begin(&reviews_answer_audit_step_work, body));
    CHECK_EQ_U64(test, reviews_answer_parse_step(&reviews_answer_audit_step_work, body), 0);
    CHECK_EQ_U64(test, reviews_answer_parse_step(&reviews_answer_audit_step_work, body), 0);
    CHECK_EQ_U64(test, reviews_answer_audit_step_work.sum.reviews, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_step_work.sum.accepted, 0);
}

static void reviews_answer_audit_step_without_begin_refused(ctest_t *test) {
    core_str_t body = core_str_from_cstr("{}");
    reviews_answer_audit_step_reset();
    CHECK_EQ_U64(test, reviews_answer_parse_step(&reviews_answer_audit_step_work, body), 0);
    CHECK_EQ_U64(test, reviews_answer_parse_step(&reviews_answer_audit_step_work, body), 0);
    CHECK_EQ_U64(test, reviews_answer_audit_step_work.sum.reviews, 0);
    CHECK_EQ_U64(test, reviews_answer_audit_step_work.sum.accepted, 0);
}

CTEST_SUITE("reviews_answer_audit_step",
            {"handle_key_reviews_refusals", reviews_answer_audit_step_handle_key_reviews_refusals},
            {"handle_key_error_refusals", reviews_answer_audit_step_handle_key_error_refusals},
            {"handle_key_scalar_refusal", reviews_answer_audit_step_handle_key_scalar_refusal},
            {"begin_null_and_empty_refused", reviews_answer_audit_step_begin_null_and_empty_refused},
            {"begin_non_object_refused", reviews_answer_audit_step_begin_non_object_refused},
            {"begin_truncated_object_refused", reviews_answer_audit_step_begin_truncated_object_refused},
            {"step_without_begin_refused", reviews_answer_audit_step_without_begin_refused})
