#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_send/tests/reviews_send_bench.h"

static bool reviews_send_json_result(outcall_result *out_result) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!reviews_send_bench_find_kind(SOURCES_OUTCALL_RESULT, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_result) return false;
    memcpy(out_result, payload, sizeof *out_result);
    return true;
}

static const reviews_send_item *reviews_send_json_start_item(void) {
    sources_send_wanted wanted;
    const reviews_send_item *item;
    if (!reviews_send_bench_open()) return NULL;
    reviews_send_bench_make_wanted(0x91U, 1U, 10U, &wanted);
    if (!reviews_send_bench_send_wanted(&wanted)) return NULL;
    item = reviews_send_find_reply(reviews_send_bench_book(), wanted.reply_id);
    if (item == NULL || !reviews_send_bench_go_for(item)) return NULL;
    return reviews_send_find_reply(reviews_send_bench_book(), wanted.reply_id);
}

static void reviews_send_json_expect_malformed(ctest_t *test, const char *body) {
    const reviews_send_item *item = reviews_send_json_start_item();
    outcall_result result;
    reviews_send_done_arg done_arg;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    CHECK(test, reviews_send_bench_answer_inline(200U, body, 0U, item->go_seq));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 1);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_RESULT), 1);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_SEND_ENDED), 0);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
    CHECK(test, reviews_send_json_result(&result));
    memcpy(&done_arg, result.done_arg, sizeof done_arg);
    CHECK_EQ_U64(test, result.outcome, 4);
    CHECK_EQ_U64(test, result.http_status, 200);
    CHECK_EQ_U64(test, result.exchanged, 1);
    CHECK_EQ_U64(test, done_arg.fail_reason, 0);
    CHECK_EQ_U64(test, done_arg.unk_reason, 4);
    CHECK_EQ_U64(test, item->state, 3);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
}

static void t_reviews_send_refusal_json_empty_body_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "");
}

static void t_reviews_send_refusal_json_root_scalar_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "123");
}

static void t_reviews_send_refusal_json_root_array_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "[]");
}

static void t_reviews_send_refusal_json_error_scalar_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "{\"error\":\"text\"}");
}

static void t_reviews_send_refusal_json_comment_array_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "{\"comment\":[]}");
}

static void t_reviews_send_refusal_json_comment_object_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "{\"comment\":{}}");
}

static void t_reviews_send_refusal_json_comment_duplicate_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "{\"comment\":\"one\",\"comment\":\"two\"}");
}

static void t_reviews_send_refusal_json_error_object_duplicate_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "{\"error\":{},\"error\":{}}");
}

static void t_reviews_send_refusal_json_error_array_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "{\"error\":[]}");
}

static void t_reviews_send_refusal_json_error_code_string_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "{\"error\":{\"code\":\"400\"}}");
}

static void t_reviews_send_refusal_json_error_code_negative_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "{\"error\":{\"code\":-1}}");
}

static void t_reviews_send_refusal_json_error_code_fraction_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "{\"error\":{\"code\":400.5}}");
}

static void t_reviews_send_refusal_json_error_code_duplicate_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "{\"error\":{\"code\":400,\"code\":401}}");
}

static void t_reviews_send_refusal_json_error_code_above_999_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "{\"error\":{\"code\":1000}}");
}

static void t_reviews_send_refusal_json_error_code_over_20_digits_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "{\"error\":{\"code\":123456789012345678901}}");
}

static void t_reviews_send_refusal_json_error_code_u64_overflow_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "{\"error\":{\"code\":18446744073709551616}}");
}

static void t_reviews_send_refusal_json_error_code_overlong_refused(ctest_t *test) {
    static char body[1200];
    static const char prefix[] = "{\"error\":{\"code\":";
    size_t prefix_len = sizeof prefix - 1U;
    memcpy(body, prefix, prefix_len);
    memset(body + prefix_len, '1', 1025U);
    memcpy(body + prefix_len + 1025U, "}}", 2U);
    body[prefix_len + 1027U] = '\0';
    reviews_send_json_expect_malformed(test, body);
}

static void t_reviews_send_refusal_json_objects_depth_64_refused(ctest_t *test) {
    static char body[512];
    size_t offset = 0U;
    for (uint32_t level = 0U; level < 63U; level++) {
        memcpy(body + offset, "{\"a\":", 5U);
        offset += 5U;
    }
    memcpy(body + offset, "{}", 2U);
    offset += 2U;
    memset(body + offset, '}', 63U);
    offset += 63U;
    body[offset] = '\0';
    reviews_send_json_expect_malformed(test, body);
}

static void t_reviews_send_refusal_json_arrays_depth_64_refused(ctest_t *test) {
    static char body[256];
    size_t offset = 0U;
    memcpy(body, "{\"a\":", 5U);
    offset = 5U;
    memset(body + offset, '[', 63U);
    offset += 63U;
    memcpy(body + offset, "1", 1U);
    offset += 1U;
    memset(body + offset, ']', 63U);
    offset += 63U;
    memcpy(body + offset, "}", 1U);
    offset += 1U;
    body[offset] = '\0';
    reviews_send_json_expect_malformed(test, body);
}

static void t_reviews_send_refusal_json_trailing_data_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "{\"comment\":\"x\"} {}");
}

static void t_reviews_send_refusal_json_truncated_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "{\"comment\":\"x\"");
}

static void t_reviews_send_refusal_json_whitespace_only_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "   ");
}

static void t_reviews_send_refusal_json_invalid_utf8_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "{\"comment\":\"\xff\"}");
}

static void reviews_send_json_expect_code_malformed(ctest_t *test, const char *body) {
    const reviews_send_item *item = reviews_send_json_start_item();
    outcall_result result;
    reviews_send_done_arg done_arg;
    CHECK(test, item != NULL);
    if (item == NULL) return;
    CHECK(test, reviews_send_bench_answer_inline(500U, body, 0U, item->go_seq));
    CHECK_EQ_U64(test, evtest_output_count(&reviews_send_bench_kit()->bench), 1);
    CHECK(test, reviews_send_json_result(&result));
    memcpy(&done_arg, result.done_arg, sizeof done_arg);
    CHECK_EQ_U64(test, result.outcome, 9);
    CHECK_EQ_U64(test, result.http_status, 500);
    CHECK_EQ_U64(test, result.exchanged, 1);
    CHECK_EQ_U64(test, done_arg.fail_reason, 0);
    CHECK_EQ_U64(test, done_arg.unk_reason, 4);
    CHECK_EQ_U64(test, item->state, 3);
    CHECK_EQ_U64(test, reviews_send_pending_count(reviews_send_bench_book()), 1);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_SEND_ENDED), 0);
    CHECK_EQ_U64(test, reviews_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), 0);
}

static void t_reviews_send_refusal_json_code_array_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "{\"error\":{\"code\":[]}}");
}

static void t_reviews_send_refusal_json_code_object_refused(ctest_t *test) {
    reviews_send_json_expect_malformed(test, "{\"error\":{\"code\":{}}}");
}

static void t_reviews_send_refusal_json_code_array_after_code_refused(ctest_t *test) {
    reviews_send_json_expect_code_malformed(test, "{\"error\":{\"code\":400,\"code\":[]}}");
}

static void t_reviews_send_refusal_json_code_object_after_code_refused(ctest_t *test) {
    reviews_send_json_expect_code_malformed(test, "{\"error\":{\"code\":400,\"code\":{}}}");
}

CTEST_SUITE("reviews_send_refusal_json",
            {"empty_body_refused", t_reviews_send_refusal_json_empty_body_refused},
            {"root_scalar_refused", t_reviews_send_refusal_json_root_scalar_refused},
            {"root_array_refused", t_reviews_send_refusal_json_root_array_refused},
            {"error_scalar_refused", t_reviews_send_refusal_json_error_scalar_refused},
            {"comment_array_refused", t_reviews_send_refusal_json_comment_array_refused},
            {"comment_object_refused", t_reviews_send_refusal_json_comment_object_refused},
            {"comment_duplicate_refused", t_reviews_send_refusal_json_comment_duplicate_refused},
            {"error_object_duplicate_refused", t_reviews_send_refusal_json_error_object_duplicate_refused},
            {"error_array_refused", t_reviews_send_refusal_json_error_array_refused},
            {"error_code_string_refused", t_reviews_send_refusal_json_error_code_string_refused},
            {"error_code_negative_refused", t_reviews_send_refusal_json_error_code_negative_refused},
            {"error_code_fraction_refused", t_reviews_send_refusal_json_error_code_fraction_refused},
            {"error_code_duplicate_refused", t_reviews_send_refusal_json_error_code_duplicate_refused},
            {"error_code_above_999_refused", t_reviews_send_refusal_json_error_code_above_999_refused},
            {"error_code_over_20_digits_refused", t_reviews_send_refusal_json_error_code_over_20_digits_refused},
            {"error_code_u64_overflow_refused", t_reviews_send_refusal_json_error_code_u64_overflow_refused},
            {"error_code_overlong_refused", t_reviews_send_refusal_json_error_code_overlong_refused},
            {"objects_depth_64_refused", t_reviews_send_refusal_json_objects_depth_64_refused},
            {"arrays_depth_64_refused", t_reviews_send_refusal_json_arrays_depth_64_refused},
            {"trailing_data_refused", t_reviews_send_refusal_json_trailing_data_refused},
            {"truncated_refused", t_reviews_send_refusal_json_truncated_refused},
            {"whitespace_only_refused", t_reviews_send_refusal_json_whitespace_only_refused},
            {"invalid_utf8_refused", t_reviews_send_refusal_json_invalid_utf8_refused},
            {"code_array_refused", t_reviews_send_refusal_json_code_array_refused},
            {"code_object_refused", t_reviews_send_refusal_json_code_object_refused},
            {"code_array_after_code_refused", t_reviews_send_refusal_json_code_array_after_code_refused},
            {"code_object_after_code_refused", t_reviews_send_refusal_json_code_object_after_code_refused})
