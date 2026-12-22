#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/telegram_send/tests/telegram_send_audit_support.h"

static void t_tg_send_audit_json_empty_body(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case(""));
}
static void t_tg_send_audit_json_syntax_error(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{broken"));
}
static void t_tg_send_audit_json_trailing_garbage(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":true}}"));
}
static void t_tg_send_audit_json_missing_ok(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"result\":{\"message_id\":1}}"));
}
static void t_tg_send_audit_json_root_array(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("[]"));
}
static void t_tg_send_audit_json_root_scalar(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("true"));
}
static void t_tg_send_audit_json_ok_not_bool_number(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":1}"));
}
static void t_tg_send_audit_json_ok_not_bool_string(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":\"true\"}"));
}
static void t_tg_send_audit_json_ok_object(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":{}}"));
}
static void t_tg_send_audit_json_ok_array(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":[]}"));
}
static void t_tg_send_audit_json_duplicate_ok(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":true,\"ok\":true}"));
}
static void t_tg_send_audit_json_duplicate_result(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":true,\"result\":{\"message_id\":1},\"result\":true}"));
}
static void t_tg_send_audit_json_duplicate_parameters(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case(
                      "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":1},"
                      "\"parameters\":{\"retry_after\":2}}"));
}
static void t_tg_send_audit_json_parameters_scalar(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":false,\"error_code\":429,\"parameters\":5}"));
}
static void t_tg_send_audit_json_parameters_array(ctest_t *test) {
    CHECK(test, telegram_send_audit_malformed_case("{\"ok\":false,\"error_code\":429,\"parameters\":[]}"));
}
static void t_tg_send_audit_json_nesting_too_deep(ctest_t *test) {
    char room[256];
    size_t cursor = 0U;
    memcpy(room + cursor, "{\"ok\":true,\"x\":", 15U);
    cursor += 15U;
    for (uint32_t index = 0U; index < 70U; index++) room[cursor++] = '[';
    for (uint32_t index = 0U; index < 70U; index++) room[cursor++] = ']';
    room[cursor++] = '}';
    room[cursor] = '\0';
    CHECK(test, telegram_send_audit_malformed_case(room));
}

CTEST_SUITE("telegram_send_audit_json",
            {"json_empty_body", t_tg_send_audit_json_empty_body},
            {"json_syntax_error", t_tg_send_audit_json_syntax_error},
            {"json_trailing_garbage", t_tg_send_audit_json_trailing_garbage},
            {"json_missing_ok", t_tg_send_audit_json_missing_ok},
            {"json_root_array", t_tg_send_audit_json_root_array},
            {"json_root_scalar", t_tg_send_audit_json_root_scalar},
            {"json_ok_not_bool_number", t_tg_send_audit_json_ok_not_bool_number},
            {"json_ok_not_bool_string", t_tg_send_audit_json_ok_not_bool_string},
            {"json_ok_object", t_tg_send_audit_json_ok_object},
            {"json_ok_array", t_tg_send_audit_json_ok_array},
            {"json_duplicate_ok", t_tg_send_audit_json_duplicate_ok},
            {"json_duplicate_result", t_tg_send_audit_json_duplicate_result},
            {"json_duplicate_parameters", t_tg_send_audit_json_duplicate_parameters},
            {"json_parameters_scalar", t_tg_send_audit_json_parameters_scalar},
            {"json_parameters_array", t_tg_send_audit_json_parameters_array},
            {"json_nesting_too_deep", t_tg_send_audit_json_nesting_too_deep}
)
