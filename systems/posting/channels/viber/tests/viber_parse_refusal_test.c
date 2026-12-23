#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/viber/tests/viber_bench.h"

static viber_capture_out parse_refusal_cap;
static viber_parse_scratch parse_refusal_scratch;

static void viber_parse_refusal_expect_bad_answer(ctest_t *test, const char *body) {
    outcall_answered_headers answer;
    outcall_result result;
    channels_done_arg done;
    size_t body_len = strlen(body);
    memset(&answer, 0, sizeof answer);
    answer.go_seq = 301;
    answer.status = 200;
    answer.outcome = 0;
    answer.exchanged = 1;
    answer.body_bytes = (uint32_t)body_len;
    viber_bench_run_parse_raw(&answer, (core_str_t){body, body_len}, &parse_refusal_cap);
    memcpy(&result, parse_refusal_cap.bytes, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    CHECK_EQ_U64(test, parse_refusal_cap.count, 1);
    CHECK_EQ_U64(test, parse_refusal_cap.kind, CHANNELS_OUTCALL_RESULT);
    CHECK_EQ_U64(test, parse_refusal_cap.len, sizeof result);
    CHECK_EQ_U64(test, result.outcome, 4);
    CHECK_EQ_U64(test, result.exchanged, 1);
    CHECK_EQ_U64(test, result.http_status, 200);
    CHECK_EQ_U64(test, done.flags, 1);
    CHECK_EQ_U64(test, done.error_code, 0);
    CHECK_EQ_U64(test, done.remote_id_bytes, 0);
}

static void viber_parse_refusal_direct(ctest_t *test, viber_parse_scratch *scratch, const char *body,
                                       size_t body_len) {
    viber_parsed parsed;
    memset(&parsed, 0x5A, sizeof parsed);
    viber_parse_body((core_str_t){body, body_len}, scratch, &parsed);
    CHECK_EQ_U64(test, parsed.outcome, 4);
    CHECK_EQ_U64(test, parsed.exchanged, 1);
    CHECK_EQ_U64(test, parsed.status_code, 0);
    CHECK_EQ_U64(test, parsed.retry_after_s, 0);
    CHECK_EQ_U64(test, parsed.token_bytes, 0);
    CHECK_EQ_U64(test, parsed.message_bytes, 0);
    CHECK_EQ_U64(test, parsed.message_token[0], 0);
    CHECK_EQ_U64(test, parsed.status_message[0], 0);
}

static void viber_parse_refusal_overlong_number(ctest_t *test, const char *prefix, const char *suffix) {
    static char body[600];
    size_t prefix_len = strlen(prefix);
    size_t suffix_len = strlen(suffix);
    size_t total = prefix_len + 300u + suffix_len;
    memcpy(body, prefix, prefix_len);
    memset(body + prefix_len, '9', 300);
    memcpy(body + prefix_len + 300u, suffix, suffix_len);
    viber_parse_refusal_direct(test, &parse_refusal_scratch, body, total);
}

static void t_parse_body_refuses_null_scratch_and_null_body_pointer(ctest_t *test) {
    const char *body = "{\"status\":3}";
    viber_parse_refusal_direct(test, NULL, body, strlen(body));
    viber_parse_refusal_direct(test, &parse_refusal_scratch, NULL, 1);
    viber_parse_refusal_direct(test, &parse_refusal_scratch, body, 0);
}

static void t_parse_body_refuses_non_number_status_and_non_string_message(ctest_t *test) {
    const char *status_text = "{\"status\":\"0\",\"status_message\":\"ok\",\"message_token\":1}";
    const char *message_number = "{\"status\":3,\"status_message\":5}";
    viber_parse_refusal_expect_bad_answer(test, status_text);
    viber_parse_refusal_expect_bad_answer(test, message_number);
}

static void t_parse_body_refuses_duplicate_status_message_and_host_keys(ctest_t *test) {
    const char *duplicate_message = "{\"status\":3,\"status_message\":\"one\",\"status_message\":\"two\"}";
    const char *duplicate_host =
        "{\"status\":0,\"status_message\":\"ok\",\"message_token\":1,"
        "\"chat_hostname\":\"one\",\"chat_hostname\":\"two\"}";
    viber_parse_refusal_expect_bad_answer(test, duplicate_message);
    viber_parse_refusal_expect_bad_answer(test, duplicate_host);
}

static void t_parse_body_refuses_status_over_ten_digits_and_uint32_overflow(ctest_t *test) {
    const char *eleven_digits = "{\"status\":10000000000,\"status_message\":\"x\"}";
    const char *uint32_overflow = "{\"status\":4294967296,\"status_message\":\"x\"}";
    viber_parse_refusal_expect_bad_answer(test, eleven_digits);
    viber_parse_refusal_expect_bad_answer(test, uint32_overflow);
}

static void t_parse_body_refuses_container_under_known_key_and_root_scalar(ctest_t *test) {
    const char *nested_container = "{\"status\":{},\"status_message\":\"x\"}";
    const char *root_scalar = "123";
    viber_parse_refusal_expect_bad_answer(test, nested_container);
    viber_parse_refusal_expect_bad_answer(test, root_scalar);
}

static void t_parse_body_refuses_overlong_status_and_token_numbers(ctest_t *test) {
    viber_parse_refusal_overlong_number(test, "{\"status\":", ",\"status_message\":\"x\"}");
    viber_parse_refusal_overlong_number(test, "{\"status\":0,\"status_message\":\"ok\",\"message_token\":", "}");
}

static void t_parse_answered_http_status_over_599_is_clamped_to_bad_answer(ctest_t *test) {
    outcall_answered_headers answer;
    outcall_result result;
    channels_done_arg done;
    memset(&answer, 0, sizeof answer);
    answer.go_seq = 302;
    answer.status = 600;
    answer.outcome = 0;
    answer.exchanged = 1;
    viber_bench_run_parse_raw(&answer, core_str_from_cstr(""), &parse_refusal_cap);
    memcpy(&result, parse_refusal_cap.bytes, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    CHECK_EQ_U64(test, parse_refusal_cap.count, 1);
    CHECK_EQ_U64(test, parse_refusal_cap.kind, CHANNELS_OUTCALL_RESULT);
    CHECK_EQ_U64(test, result.http_status, 0);
    CHECK_EQ_U64(test, result.outcome, 4);
    CHECK_EQ_U64(test, result.exchanged, 1);
    CHECK_EQ_U64(test, done.flags, 1);
}

static void t_refused_status_without_message_still_tells_the_person(ctest_t *test) {
    outcall_answered_headers answer;
    outcall_result result;
    channels_done_arg done;
    const char *body = "{\"status\":3}";
    size_t body_len = strlen(body);
    memset(&answer, 0, sizeof answer);
    answer.go_seq = 303;
    answer.status = 200;
    answer.outcome = 0;
    answer.exchanged = 1;
    answer.body_bytes = (uint32_t)body_len;
    viber_bench_run_parse_raw(&answer, (core_str_t){body, body_len}, &parse_refusal_cap);
    memcpy(&result, parse_refusal_cap.bytes, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    CHECK_EQ_U64(test, parse_refusal_cap.count, 2);
    CHECK_EQ_U64(test, parse_refusal_cap.first_kind, CHANNELS_REFUSAL_TEXT);
    CHECK_EQ_U64(test, parse_refusal_cap.kind, CHANNELS_OUTCALL_RESULT);
    CHECK(test, parse_refusal_cap.refusal_len > sizeof(channels_refusal_text));
    CHECK_EQ_U64(test, result.outcome, 1);
    CHECK_EQ_U64(test, result.exchanged, 1);
    CHECK_EQ_U64(test, result.http_status, 200);
    CHECK_EQ_U64(test, done.flags, 1);
    CHECK_EQ_U64(test, done.error_code, 3);
    CHECK_EQ_U64(test, done.remote_id_bytes, 0);
}

static void t_body_from_event_refuses_null_tail_with_nonzero_body_bytes(ctest_t *test) {
    outcall_answered_headers answer;
    outcall_result result;
    viber_parse_input input = {NULL, 2, NULL, 0};
    memset(&answer, 0, sizeof answer);
    answer.go_seq = 304;
    answer.status = 200;
    answer.outcome = 0;
    answer.exchanged = 1;
    answer.body_bytes = 2;
    viber_bench_run_parse(&answer, &input, &parse_refusal_cap);
    memcpy(&result, parse_refusal_cap.bytes, sizeof result);
    CHECK_EQ_U64(test, parse_refusal_cap.count, 1);
    CHECK_EQ_U64(test, parse_refusal_cap.kind, CHANNELS_OUTCALL_RESULT);
    CHECK_EQ_U64(test, result.outcome, 4);
    CHECK_EQ_U64(test, result.exchanged, 1);
    CHECK_EQ_U64(test, result.http_status, 200);
}

CTEST_SUITE("viber_parse_refusal",
            {"parse_body_refuses_null_scratch_and_null_body_pointer",
             t_parse_body_refuses_null_scratch_and_null_body_pointer},
            {"parse_body_refuses_non_number_status_and_non_string_message",
             t_parse_body_refuses_non_number_status_and_non_string_message},
            {"parse_body_refuses_duplicate_status_message_and_host_keys",
             t_parse_body_refuses_duplicate_status_message_and_host_keys},
            {"parse_body_refuses_status_over_ten_digits_and_uint32_overflow",
             t_parse_body_refuses_status_over_ten_digits_and_uint32_overflow},
            {"parse_body_refuses_container_under_known_key_and_root_scalar",
             t_parse_body_refuses_container_under_known_key_and_root_scalar},
            {"parse_body_refuses_overlong_status_and_token_numbers",
             t_parse_body_refuses_overlong_status_and_token_numbers},
            {"parse_answered_http_status_over_599_is_clamped_to_bad_answer",
             t_parse_answered_http_status_over_599_is_clamped_to_bad_answer},
            {"refused_status_without_message_still_tells_the_person",
             t_refused_status_without_message_still_tells_the_person},
            {"body_from_event_refuses_null_tail_with_nonzero_body_bytes",
             t_body_from_event_refuses_null_tail_with_nonzero_body_bytes})
