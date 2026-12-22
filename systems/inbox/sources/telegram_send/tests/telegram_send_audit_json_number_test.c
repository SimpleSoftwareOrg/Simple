#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/telegram_send/tests/telegram_send_audit_support.h"

static void t_tg_send_audit_json_duplicate_error_code(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":false,\"error_code\":400,\"error_code\":400}"));
}
static void t_tg_send_audit_json_error_code_above_uint32(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":false,\"error_code\":4294967296}"));
}
static void t_tg_send_audit_json_error_code_overflow(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":false,\"error_code\":18446744073709551616}"));
}
static void t_tg_send_audit_json_error_code_fraction(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":false,\"error_code\":1.5}"));
}
static void t_tg_send_audit_json_error_code_string(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":false,\"error_code\":\"400\"}"));
}
static void t_tg_send_audit_json_error_code_object(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":false,\"error_code\":{}}"));
}
static void t_tg_send_audit_json_error_code_array(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":false,\"error_code\":[]}"));
}
static void t_tg_send_audit_json_message_id_duplicate(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":true,\"result\":{\"message_id\":1,\"message_id\":2}}"));
}
static void t_tg_send_audit_json_message_id_above_int64(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":true,\"result\":{\"message_id\":9223372036854775808}}"));
}
static void t_tg_send_audit_json_message_id_overflow(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":true,\"result\":{\"message_id\":18446744073709551616}}"));
}
static void t_tg_send_audit_json_message_id_object(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":true,\"result\":{\"message_id\":{}}}"));
}
static void t_tg_send_audit_json_retry_after_zero(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case(
                      "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":0}}"));
}
static void t_tg_send_audit_json_retry_after_negative(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case(
                      "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":-1}}"));
}
static void t_tg_send_audit_json_retry_after_string(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case(
                      "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":\"1\"}}"));
}
static void t_tg_send_audit_json_retry_after_overflow(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case(
                      "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":18446744073709551616}}"));
}
static void t_tg_send_audit_json_retry_after_duplicate(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case(
                      "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":1,\"retry_after\":2}}"));
}
static void t_tg_send_audit_json_retry_after_object(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case(
                      "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":{}}}"));
}
static void t_tg_send_audit_json_retry_after_array(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case(
                      "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":[]}}"));
}

CTEST_SUITE("telegram_send_audit_json_number",
            {"json_duplicate_error_code", t_tg_send_audit_json_duplicate_error_code},
            {"json_error_code_above_uint32", t_tg_send_audit_json_error_code_above_uint32},
            {"json_error_code_overflow", t_tg_send_audit_json_error_code_overflow},
            {"json_error_code_fraction", t_tg_send_audit_json_error_code_fraction},
            {"json_error_code_string", t_tg_send_audit_json_error_code_string},
            {"json_error_code_object", t_tg_send_audit_json_error_code_object},
            {"json_error_code_array", t_tg_send_audit_json_error_code_array},
            {"json_message_id_duplicate", t_tg_send_audit_json_message_id_duplicate},
            {"json_message_id_above_int64", t_tg_send_audit_json_message_id_above_int64},
            {"json_message_id_overflow", t_tg_send_audit_json_message_id_overflow},
            {"json_message_id_object", t_tg_send_audit_json_message_id_object},
            {"json_retry_after_zero", t_tg_send_audit_json_retry_after_zero},
            {"json_retry_after_negative", t_tg_send_audit_json_retry_after_negative},
            {"json_retry_after_string", t_tg_send_audit_json_retry_after_string},
            {"json_retry_after_overflow", t_tg_send_audit_json_retry_after_overflow},
            {"json_retry_after_duplicate", t_tg_send_audit_json_retry_after_duplicate},
            {"json_retry_after_object", t_tg_send_audit_json_retry_after_object},
            {"json_retry_after_array", t_tg_send_audit_json_retry_after_array}
)
