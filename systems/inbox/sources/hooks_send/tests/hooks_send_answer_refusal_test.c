#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/hooks_send/tests/hooks_send_bench.h"

typedef struct hooks_send_answer_refusal_case {
    const char *json;
    uint16_t status;
    uint8_t outcome;
    uint8_t ended_outcome;
    uint8_t reason;
    uint8_t reserved;
} hooks_send_answer_refusal_case;

static bool hooks_send_answer_refusal_last_result(outcall_result *out_res) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_send_bench_find_kind(SOURCES_OUTCALL_RESULT, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_res) return false;
    memcpy(out_res, payload, sizeof *out_res);
    return true;
}

static bool hooks_send_answer_refusal_last_ended(sources_send_ended *out_end) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_send_bench_find_kind(SOURCES_SEND_ENDED, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_end) return false;
    memcpy(out_end, payload, sizeof *out_end);
    return true;
}

static const hooks_send_item *hooks_send_answer_refusal_start_go(ctest_t *test, uint8_t tag,
                                                                 uint64_t seq) {
    sources_send_wanted wanted;
    const hooks_send_item *item;
    hooks_send_bench_make_wanted(tag, seq, 42U, &wanted);
    CHECK(test, hooks_send_bench_send_wanted_long(&wanted));
    item = hooks_send_find_reply(hooks_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL);
    CHECK(test, hooks_send_bench_go_for(item));
    return hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
}

static bool hooks_send_answer_refusal_finish_from_res(const hooks_send_item *item,
                                                      const outcall_result *res) {
    hooks_send_done_arg done_arg;
    hooks_send_done_spec spec = {.call = item->call, .retry_s = res->retry_after_s,
                                 .status = res->http_status, .outcome = res->outcome,
                                 .done_arg = &done_arg};
    memcpy(&done_arg, res->done_arg, sizeof done_arg);
    return hooks_send_bench_done(&spec);
}

static bool hooks_send_answer_refusal_zero_hash(const uint8_t *bytes) {
    for (uint32_t index = 0U; index < SOURCES_HASH_BYTES; index++) {
        if (bytes[index] != 0U) return false;
    }
    return true;
}

static void hooks_send_answer_refusal_expect_case(ctest_t *test,
                                                  const hooks_send_answer_refusal_case *expected) {
    const hooks_send_item *item;
    static outcall_result result;
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_answer_refusal_start_go(test, 0x21U, 10U);
    CHECK(test, item != NULL);
    CHECK(test, hooks_send_bench_answer_inline(expected->status, expected->json, 0U, item->go_seq));
    CHECK(test, hooks_send_answer_refusal_last_result(&result));
    CHECK_EQ_U64(test, result.outcome, expected->outcome);
    CHECK_EQ_U64(test, result.retry_after_s, 0);
    CHECK(test, hooks_send_answer_refusal_zero_hash(result.done_arg));
    CHECK(test, hooks_send_answer_refusal_finish_from_res(item, &result));
    CHECK(test, hooks_send_answer_refusal_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, expected->ended_outcome);
    CHECK_EQ_U64(test, ended.reason, expected->reason);
    CHECK_EQ_U64(test, ended.http_status, expected->status);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
    CHECK(test, hooks_send_bench_all_outputs_lack(expected->json));
}

static void t_hooks_send_answer_refusal_http_413_without_error_too_large(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{}", .status = 413U, .outcome = 5, .ended_outcome = 2, .reason = 1};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_400_without_error_refused(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{}", .status = 400U, .outcome = 1, .ended_outcome = 2, .reason = 1};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_499_without_error_refused(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{}", .status = 499U, .outcome = 1, .ended_outcome = 2, .reason = 1};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_401_without_error_unauthorized(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{}", .status = 401U, .outcome = 6, .ended_outcome = 2, .reason = 3};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_403_without_error_unauthorized(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{}", .status = 403U, .outcome = 6, .ended_outcome = 2, .reason = 3};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_error_code_368_refused(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{\"error\":{\"code\":368}}", .status = 400U, .outcome = 1, .ended_outcome = 2, .reason = 1};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_error_code_10_unauthorized(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{\"error\":{\"code\":10}}", .status = 400U, .outcome = 6, .ended_outcome = 2, .reason = 3};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_error_code_200_unauthorized(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{\"error\":{\"code\":200}}", .status = 400U, .outcome = 6, .ended_outcome = 2, .reason = 3};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_error_code_299_unauthorized(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{\"error\":{\"code\":299}}", .status = 400U, .outcome = 6, .ended_outcome = 2, .reason = 3};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_error_code_199_bad_answer(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{\"error\":{\"code\":199}}", .status = 400U, .outcome = 9, .ended_outcome = 3, .reason = 4};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_error_code_300_bad_answer(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{\"error\":{\"code\":300}}", .status = 400U, .outcome = 9, .ended_outcome = 3, .reason = 4};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_error_code_17_limited(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{\"error\":{\"code\":17}}", .status = 400U, .outcome = 7, .ended_outcome = 2, .reason = 1};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_error_code_32_limited(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{\"error\":{\"code\":32}}", .status = 400U, .outcome = 7, .ended_outcome = 2, .reason = 1};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_error_code_613_limited(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{\"error\":{\"code\":613}}", .status = 400U, .outcome = 7, .ended_outcome = 2, .reason = 1};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_status_429_without_error_limited(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{}", .status = 429U, .outcome = 7, .ended_outcome = 2, .reason = 1};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_status_599_server_unknown(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{}", .status = 599U, .outcome = 9, .ended_outcome = 3, .reason = 4};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_status_201_fallback_unknown(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{}", .status = 201U, .outcome = 9, .ended_outcome = 3, .reason = 4};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_status_201_valid_id_unknown(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{\"id\":\"fake_reply_201\"}", .status = 201U, .outcome = 9, .ended_outcome = 3, .reason = 4};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_200_id_with_error_100_refused(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{\"id\":\"fake_reply_200\",\"error\":{\"code\":100}}",
        .status = 200U, .outcome = 1, .ended_outcome = 2, .reason = 1};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_200_id_with_error_no_code_bad_answer(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{\"id\":\"fake_reply_200b\",\"error\":{}}",
        .status = 200U, .outcome = 4, .ended_outcome = 3, .reason = 4};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

static void t_hooks_send_answer_refusal_http_200_error_code_999999_bad_answer(ctest_t *test) {
    static const hooks_send_answer_refusal_case expected = {
        .json = "{\"error\":{\"code\":999999}}", .status = 200U, .outcome = 9, .ended_outcome = 3, .reason = 4};
    hooks_send_answer_refusal_expect_case(test, &expected);
}

CTEST_SUITE("hooks_send_answer_refusal",
            {"http_413_without_error_too_large", t_hooks_send_answer_refusal_http_413_without_error_too_large},
            {"http_400_without_error_refused", t_hooks_send_answer_refusal_http_400_without_error_refused},
            {"http_499_without_error_refused", t_hooks_send_answer_refusal_http_499_without_error_refused},
            {"http_401_without_error_unauthorized",
             t_hooks_send_answer_refusal_http_401_without_error_unauthorized},
            {"http_403_without_error_unauthorized",
             t_hooks_send_answer_refusal_http_403_without_error_unauthorized},
            {"http_error_code_368_refused", t_hooks_send_answer_refusal_http_error_code_368_refused},
            {"http_error_code_10_unauthorized", t_hooks_send_answer_refusal_http_error_code_10_unauthorized},
            {"http_error_code_200_unauthorized", t_hooks_send_answer_refusal_http_error_code_200_unauthorized},
            {"http_error_code_299_unauthorized", t_hooks_send_answer_refusal_http_error_code_299_unauthorized},
            {"http_error_code_199_bad_answer", t_hooks_send_answer_refusal_http_error_code_199_bad_answer},
            {"http_error_code_300_bad_answer", t_hooks_send_answer_refusal_http_error_code_300_bad_answer},
            {"http_error_code_17_limited", t_hooks_send_answer_refusal_http_error_code_17_limited},
            {"http_error_code_32_limited", t_hooks_send_answer_refusal_http_error_code_32_limited},
            {"http_error_code_613_limited", t_hooks_send_answer_refusal_http_error_code_613_limited},
            {"http_status_429_without_error_limited",
             t_hooks_send_answer_refusal_http_status_429_without_error_limited},
            {"http_status_599_server_unknown", t_hooks_send_answer_refusal_http_status_599_server_unknown},
            {"http_status_201_fallback_unknown", t_hooks_send_answer_refusal_http_status_201_fallback_unknown},
            {"http_status_201_valid_id_unknown", t_hooks_send_answer_refusal_http_status_201_valid_id_unknown},
            {"http_200_id_with_error_100_refused",
             t_hooks_send_answer_refusal_http_200_id_with_error_100_refused},
            {"http_200_id_with_error_no_code_bad_answer",
             t_hooks_send_answer_refusal_http_200_id_with_error_no_code_bad_answer},
            {"http_200_error_code_999999_bad_answer",
             t_hooks_send_answer_refusal_http_200_error_code_999999_bad_answer})
