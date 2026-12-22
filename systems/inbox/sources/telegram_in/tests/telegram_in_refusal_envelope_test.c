#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/telegram_in/tests/telegram_in_bench.h"

static char telegram_in_refusal_envelope_long_body[20000];

static void telegram_in_refusal_envelope_check_bad(ctest_t *test, const char *body) {
    ev_head head;
    const unsigned char *payload = NULL;
    sources_poll_ended ended;
    CHECK(test, telegram_in_bench_open());
    CHECK(test, telegram_in_bench_add_chat(1));
    CHECK(test, telegram_in_bench_tick(BENCH_BASE_TIME_S));
    CHECK(test, telegram_in_bench_answer_inline(200, body));
    CHECK(test, telegram_in_bench_find_kind(SOURCES_POLL_ENDED, 0, &head, &payload));
    memcpy(&ended, payload, sizeof ended);
    CHECK_EQ_U64(test, ended.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_TEXT_SPAN), 0);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_RECIPIENT_BLOB), 0);
    CHECK_EQ_U64(test, telegram_in_bench_count_kind(SOURCES_OFFSET_ADVANCED), 0);
    CHECK_EQ_I64(test, telegram_in_offset(telegram_in_bench_poll()), 0);
}

static void telegram_in_refusal_envelope_check_long_number(ctest_t *test, const char *prefix, const char *suffix) {
    CHECK(test, telegram_in_bench_fill_long_number(telegram_in_refusal_envelope_long_body,
                                                   sizeof telegram_in_refusal_envelope_long_body, prefix, suffix));
    telegram_in_refusal_envelope_check_bad(test, telegram_in_refusal_envelope_long_body);
}

static void t_telegram_in_envelope_malformed_key_refused(ctest_t *test) {
    telegram_in_refusal_envelope_check_bad(test, "{\"ok\":true,}");
}

static void t_telegram_in_root_unknown_key_missing_value_refused(ctest_t *test) {
    telegram_in_refusal_envelope_check_bad(test, "{\"ok\":true,\"result\":[],\"extra\":}");
}

static void t_telegram_in_root_unknown_key_container_error_refused(ctest_t *test) {
    telegram_in_refusal_envelope_check_bad(test, "{\"ok\":true,\"result\":[],\"extra\":[}");
}

static void t_telegram_in_root_ok_not_bool_refused(ctest_t *test) {
    telegram_in_refusal_envelope_check_bad(test, "{\"ok\":1}");
}

static void t_telegram_in_error_code_non_number_refused(ctest_t *test) {
    telegram_in_refusal_envelope_check_bad(test, "{\"error_code\":\"409\"}");
}

static void t_telegram_in_error_code_non_integer_refused(ctest_t *test) {
    telegram_in_refusal_envelope_check_bad(test, "{\"error_code\":409.5}");
}

static void t_telegram_in_error_code_negative_refused(ctest_t *test) {
    telegram_in_refusal_envelope_check_bad(test, "{\"error_code\":-1}");
}

static void t_telegram_in_error_code_above_999_refused(ctest_t *test) {
    telegram_in_refusal_envelope_check_bad(test, "{\"error_code\":1000}");
}

static void t_telegram_in_error_code_overlong_number_refused(ctest_t *test) {
    telegram_in_refusal_envelope_check_long_number(test, "{\"error_code\":", "}");
}

static void t_telegram_in_parameters_not_object_refused(ctest_t *test) {
    telegram_in_refusal_envelope_check_bad(test, "{\"parameters\":[]}");
}

static void t_telegram_in_parameters_trailing_comma_refused(ctest_t *test) {
    telegram_in_refusal_envelope_check_bad(test, "{\"parameters\":{\"retry_after\":1,}}");
}

static void t_telegram_in_parameters_unknown_key_missing_value_refused(ctest_t *test) {
    telegram_in_refusal_envelope_check_bad(test, "{\"parameters\":{\"other\":}}");
}

static void t_telegram_in_retry_after_non_number_refused(ctest_t *test) {
    telegram_in_refusal_envelope_check_bad(test, "{\"parameters\":{\"retry_after\":\"1\"}}");
}

static void t_telegram_in_retry_after_non_integer_refused(ctest_t *test) {
    telegram_in_refusal_envelope_check_bad(test, "{\"parameters\":{\"retry_after\":1.5}}");
}

static void t_telegram_in_retry_after_negative_refused(ctest_t *test) {
    telegram_in_refusal_envelope_check_bad(test, "{\"parameters\":{\"retry_after\":-1}}");
}

static void t_telegram_in_retry_after_above_3600_refused(ctest_t *test) {
    telegram_in_refusal_envelope_check_bad(test, "{\"parameters\":{\"retry_after\":3601}}");
}

static void t_telegram_in_retry_after_overlong_number_refused(ctest_t *test) {
    telegram_in_refusal_envelope_check_long_number(test, "{\"parameters\":{\"retry_after\":", "}}");
}

CTEST_SUITE("telegram_in_refusal_envelope",
            {"envelope_malformed_key_refused", t_telegram_in_envelope_malformed_key_refused},
            {"root_unknown_key_missing_value_refused", t_telegram_in_root_unknown_key_missing_value_refused},
            {"root_unknown_key_container_error_refused",
             t_telegram_in_root_unknown_key_container_error_refused},
            {"root_ok_not_bool_refused", t_telegram_in_root_ok_not_bool_refused},
            {"error_code_non_number_refused", t_telegram_in_error_code_non_number_refused},
            {"error_code_non_integer_refused", t_telegram_in_error_code_non_integer_refused},
            {"error_code_negative_refused", t_telegram_in_error_code_negative_refused},
            {"error_code_above_999_refused", t_telegram_in_error_code_above_999_refused},
            {"error_code_overlong_number_refused", t_telegram_in_error_code_overlong_number_refused},
            {"parameters_not_object_refused", t_telegram_in_parameters_not_object_refused},
            {"parameters_trailing_comma_refused", t_telegram_in_parameters_trailing_comma_refused},
            {"parameters_unknown_key_missing_value_refused",
             t_telegram_in_parameters_unknown_key_missing_value_refused},
            {"retry_after_non_number_refused", t_telegram_in_retry_after_non_number_refused},
            {"retry_after_non_integer_refused", t_telegram_in_retry_after_non_integer_refused},
            {"retry_after_negative_refused", t_telegram_in_retry_after_negative_refused},
            {"retry_after_above_3600_refused", t_telegram_in_retry_after_above_3600_refused},
            {"retry_after_overlong_number_refused", t_telegram_in_retry_after_overlong_number_refused})
