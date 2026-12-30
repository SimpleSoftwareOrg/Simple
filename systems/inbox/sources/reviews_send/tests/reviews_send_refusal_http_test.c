#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_send/tests/reviews_send_bench.h"

typedef struct reviews_send_http_expect {
    uint8_t result_outcome;
    uint8_t fail_reason;
    uint8_t unk_reason;
    uint8_t result_exchanged;
} reviews_send_http_expect;

static bool reviews_send_http_result(outcall_result *out_result) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!reviews_send_bench_find_kind(SOURCES_OUTCALL_RESULT, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_result) return false;
    memcpy(out_result, payload, sizeof *out_result);
    return true;
}

static const reviews_send_item *reviews_send_http_open_item(void) {
    sources_send_wanted wanted;
    const reviews_send_item *item;
    if (!reviews_send_bench_open()) return NULL;
    reviews_send_bench_make_wanted(0x94U, 1U, 10U, &wanted);
    if (!reviews_send_bench_send_wanted(&wanted)) return NULL;
    item = reviews_send_find_reply(reviews_send_bench_book(), wanted.reply_id);
    if (item == NULL || !reviews_send_bench_go_for(item)) return NULL;
    return reviews_send_find_reply(reviews_send_bench_book(), wanted.reply_id);
}

static void reviews_send_http_only_result(ctest_t *test) {
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 1);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_RESULT), 1);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_SEND_ENDED), 0);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
}

static void reviews_send_http_check(ctest_t *test, uint16_t status, const char *body,
                                    const reviews_send_http_expect *expect) {
    const reviews_send_item *item = reviews_send_http_open_item();
    outcall_result result;
    reviews_send_done_arg done_arg;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    CHECK(test, reviews_send_bench_answer_inline(status, body, 0U, item->go_seq));
    reviews_send_http_only_result(test);
    CHECK(test, reviews_send_http_result(&result));
    memcpy(&done_arg, result.done_arg, sizeof done_arg);
    CHECK_EQ_U64(test, result.outcome, expect->result_outcome);
    CHECK_EQ_U64(test, result.http_status, status);
    CHECK_EQ_U64(test, result.exchanged, expect->result_exchanged);
    CHECK_EQ_U64(test, result.retry_after_s, 0);
    CHECK_EQ_U64(test, done_arg.fail_reason, expect->fail_reason);
    CHECK_EQ_U64(test, done_arg.unk_reason, expect->unk_reason);
    CHECK_EQ_U64(test, item->state, 3);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
}

static void t_reviews_send_refusal_http_200_missing_comment(ctest_t *test) {
    reviews_send_http_expect expect = {.result_outcome = 4, .fail_reason = 0, .unk_reason = 4,
                                       .result_exchanged = 1};
    reviews_send_http_check(test, 200U, "{}", &expect);
}

static void t_reviews_send_refusal_http_200_comment_with_error_no_code(ctest_t *test) {
    reviews_send_http_expect expect = {.result_outcome = 4, .fail_reason = 0, .unk_reason = 4,
                                       .result_exchanged = 1};
    reviews_send_http_check(test, 200U, "{\"comment\":\"x\",\"error\":{}}", &expect);
}

static void t_reviews_send_refusal_http_200_comment_with_error_code(ctest_t *test) {
    reviews_send_http_expect expect = {.result_outcome = 1, .fail_reason = 1, .unk_reason = 0,
                                       .result_exchanged = 1};
    reviews_send_http_check(test, 200U, "{\"comment\":\"x\",\"error\":{\"code\":400}}", &expect);
}

static void t_reviews_send_refusal_http_200_comment_with_error_code_429(ctest_t *test) {
    reviews_send_http_expect expect = {.result_outcome = 7, .fail_reason = 1, .unk_reason = 0,
                                       .result_exchanged = 1};
    reviews_send_http_check(test, 200U, "{\"comment\":\"x\",\"error\":{\"code\":429}}", &expect);
}

static void t_reviews_send_refusal_http_201_not_ok(ctest_t *test) {
    reviews_send_http_expect expect = {.result_outcome = 1, .fail_reason = 1, .unk_reason = 0,
                                       .result_exchanged = 1};
    reviews_send_http_check(test, 201U, "{\"comment\":\"x\"}", &expect);
}

static void t_reviews_send_refusal_http_403_bad_config(ctest_t *test) {
    reviews_send_http_expect expect = {.result_outcome = 6, .fail_reason = 3, .unk_reason = 0,
                                       .result_exchanged = 1};
    reviews_send_http_check(test, 403U, "{}", &expect);
}

static void t_reviews_send_refusal_http_413_too_large(ctest_t *test) {
    reviews_send_http_expect expect = {.result_outcome = 5, .fail_reason = 1, .unk_reason = 0,
                                       .result_exchanged = 1};
    reviews_send_http_check(test, 413U, "{}", &expect);
}

static void t_reviews_send_refusal_http_404_refused(ctest_t *test) {
    reviews_send_http_expect expect = {.result_outcome = 1, .fail_reason = 1, .unk_reason = 0,
                                       .result_exchanged = 1};
    reviews_send_http_check(test, 404U, "{}", &expect);
}

static void t_reviews_send_refusal_http_500_error_code_400_is_unknown(ctest_t *test) {
    reviews_send_http_expect expect = {.result_outcome = 9, .fail_reason = 0, .unk_reason = 4,
                                       .result_exchanged = 1};
    reviews_send_http_check(test, 500U, "{\"error\":{\"code\":400}}", &expect);
}

static void t_reviews_send_refusal_http_500_error_code_429_is_unknown(ctest_t *test) {
    reviews_send_http_expect expect = {.result_outcome = 9, .fail_reason = 0, .unk_reason = 4,
                                       .result_exchanged = 1};
    reviews_send_http_check(test, 500U, "{\"error\":{\"code\":429}}", &expect);
}

static void t_reviews_send_refusal_http_599_unknown(ctest_t *test) {
    reviews_send_http_expect expect = {.result_outcome = 9, .fail_reason = 0, .unk_reason = 4,
                                       .result_exchanged = 1};
    reviews_send_http_check(test, 599U, "{}", &expect);
}

CTEST_SUITE("reviews_send_refusal_http",
            {"http_200_missing_comment", t_reviews_send_refusal_http_200_missing_comment},
            {"http_200_comment_with_error_no_code",
             t_reviews_send_refusal_http_200_comment_with_error_no_code},
            {"http_200_comment_with_error_code", t_reviews_send_refusal_http_200_comment_with_error_code},
            {"http_200_comment_with_error_code_429",
             t_reviews_send_refusal_http_200_comment_with_error_code_429},
            {"http_201_not_ok", t_reviews_send_refusal_http_201_not_ok},
            {"http_403_bad_config", t_reviews_send_refusal_http_403_bad_config},
            {"http_413_too_large", t_reviews_send_refusal_http_413_too_large},
            {"http_404_refused", t_reviews_send_refusal_http_404_refused},
            {"http_500_error_code_400_is_unknown",
             t_reviews_send_refusal_http_500_error_code_400_is_unknown},
            {"http_500_error_code_429_is_unknown",
             t_reviews_send_refusal_http_500_error_code_429_is_unknown},
            {"http_599_unknown", t_reviews_send_refusal_http_599_unknown})
