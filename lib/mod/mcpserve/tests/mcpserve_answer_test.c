#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

static const char initialize_body[] =
    "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-06-18\"}}";
static const char list_body[] = "{\"jsonrpc\":\"2.0\",\"id\":\"list-1\",\"method\":\"tools/list\"}";
static const char help_body[] = "{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"tools/call\",\"params\":{\"name\":\"kiosk\","
                                "\"arguments\":{\"action\":\"help\"}}}";
static const char notice_body[] = "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}";
static const char broken_body[] = "{\"jsonrpc\":\"2.0\",\"id\":";
static const menu_oracle_mode admitted = {1, {0}, NULL};

static void open_bench(ctest_t *test) {
    CHECK(test, mcpserve_bench_open());
}

static bench_http request_of(uint64_t conn, const char *body) {
    bench_http http = mcpserve_bench_call(conn, "someone@example.test", body);
    return http;
}

static void check_as_today(ctest_t *test, const bench_http *http) {
    CHECK_EQ_I64(test, bench_step_http(http), EVTEST_OK);
    CHECK(test, mcpserve_bench_count(BENCH_SEND) >= 1u);
    CHECK(test, bench_same_answer(http->conn, http, &admitted));
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_PENDING), 0);
    CHECK_EQ_U64(test, bench_used(), 0);
}

static void t_initialize_is_answered_as_today(ctest_t *test) {
    bench_http http = request_of(11, initialize_body);
    open_bench(test);
    check_as_today(test, &http);
}

static void t_the_tool_list_is_answered_as_today(ctest_t *test) {
    bench_http http = request_of(12, list_body);
    open_bench(test);
    check_as_today(test, &http);
}

static void t_a_notification_is_answered_as_today(ctest_t *test) {
    bench_http http = request_of(13, notice_body);
    open_bench(test);
    check_as_today(test, &http);
}

static void t_a_broken_body_is_answered_as_today(ctest_t *test) {
    bench_http http = request_of(14, broken_body);
    open_bench(test);
    check_as_today(test, &http);
}

static void t_an_empty_version_header_answers_as_today(ctest_t *test) {
    bench_http http = request_of(15, list_body);
    http.version = "";
    open_bench(test);
    check_as_today(test, &http);
    http.version = "1999-01-01";
    check_as_today(test, &http);
}

static void t_an_empty_method_header_answers_as_today(ctest_t *test) {
    bench_http http = request_of(16, list_body);
    http.method = "";
    open_bench(test);
    check_as_today(test, &http);
    http.method = "tools/call";
    check_as_today(test, &http);
    http.method = NULL;
    http.name = "";
    check_as_today(test, &http);
}

static void check_bare_500(ctest_t *test, uint64_t conn) {
    static const char bare[] = "HTTP/1.1 500 Internal Server Error\r\n";
    char answer[256];
    uint32_t bytes = mcpserve_bench_answer(conn, answer, sizeof answer);
    CHECK(test, bytes > sizeof bare - 1u);
    CHECK_EQ_MEM(test, answer, sizeof bare - 1u, bare, sizeof bare - 1u);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND), 1);
}

static void t_a_part_without_its_bit_is_refused(ctest_t *test) {
    bench_http http = request_of(17, list_body);
    open_bench(test);
    http.version = "2025-06-18";
    http.force_headers = 1;
    http.headers = HTTP_HEADER_METHOD;
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    check_bare_500(test, 17);
    CHECK_EQ_U64(test, bench_calls()->damaged, 1);
    http.version = NULL;
    http.method = "tools/list";
    http.headers = HTTP_HEADER_VERSION;
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    check_bare_500(test, 17);
    http.method = NULL;
    http.name = "tally_add";
    http.headers = HTTP_HEADER_VERSION | HTTP_HEADER_METHOD;
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    check_bare_500(test, 17);
    CHECK_EQ_U64(test, bench_calls()->damaged, 3);
}

static unsigned char packed[MENU_ARGS_ROOM];

static void t_a_stored_header_value_past_the_bits_is_refused(ctest_t *test) {
    bench_http http = request_of(18, list_body);
    evtest_event event = {.kind = BENCH_RECEIVED, .time_us = bench_t0, .stored = true, .payload = packed};
    open_bench(test);
    http.force_headers = 1;
    http.headers = 8;
    event.len = bench_pack(&http, packed, sizeof packed);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_INVALID);
    CHECK_EQ_I64(test, evtest_kit_step(mcpserve_bench_kit(), &event), EVTEST_OK);
    check_bare_500(test, 18);
    CHECK_EQ_U64(test, bench_calls()->damaged, 1);
}

static void t_a_bit_with_an_empty_part_is_not_damage(ctest_t *test) {
    bench_http http = request_of(19, list_body);
    open_bench(test);
    http.force_headers = 1;
    http.headers = HTTP_HEADER_VERSION | HTTP_HEADER_METHOD | HTTP_HEADER_NAME;
    check_as_today(test, &http);
    CHECK_EQ_U64(test, bench_calls()->damaged, 0);
}

enum { HELP_SUMMARY = 4096, HELP_ANSWER = 1024, FORGED_VERDICT = 8, FORGED_CLASS = 1 };

static char first_help[HELP_ANSWER];
static char next_help[HELP_ANSWER];

static void step_help(ctest_t *test, const bench_http *http) {
    CHECK_EQ_I64(test, bench_step_http(http), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND), 1);
    CHECK_EQ_U64(test, mcpserve_bench_outputs(), 1);
    CHECK_EQ_U64(test, bench_used(), 0);
    CHECK(test, mcpserve_bench_answer_has(http->conn, "One line for each action"));
}

static void same_help(ctest_t *test, const bench_http *http, uint32_t first) {
    CHECK(test, first > 0u && first < HELP_ANSWER);
    CHECK_EQ_U64(test, mcpserve_bench_answer(http->conn, next_help, sizeof next_help), first);
    CHECK_EQ_MEM(test, next_help, first, first_help, first);
}

static void t_help_is_one_answer_for_every_caller_and_no_call(ctest_t *test) {
    static char summary[HELP_SUMMARY];
    uint32_t first = 0;
    endpoints_state *table = mcpserve_bench_table();
    bench_http http = request_of(20, help_body);
    menu_default(table);
    memset(summary, 'a', sizeof summary);
    memcpy(summary, "see help", sizeof "see help" - 1u);
    table->menu.families[1].summary = menu_put(table, summary, sizeof summary);
    CHECK(test, bench_open_with(table));
    step_help(test, &http);
    first = mcpserve_bench_answer(http.conn, first_help, sizeof first_help);
    http.check = (caller_check){0};
    http.email = NULL;
    step_help(test, &http);
    same_help(test, &http, first);
    http.check = (caller_check){1, 1, FORGED_VERDICT, FORGED_CLASS, BENCH_MODE_ENFORCE, 0, 0, 0, 0, 0};
    step_help(test, &http);
    same_help(test, &http, first);
}

CTEST_SUITE("mcpserve_answer", {"help_is_one_answer_for_every_caller", t_help_is_one_answer_for_every_caller_and_no_call},
            {"initialize_is_answered_as_today", t_initialize_is_answered_as_today},
            {"the_tool_list_is_answered_as_today", t_the_tool_list_is_answered_as_today},
            {"a_notification_is_answered_as_today", t_a_notification_is_answered_as_today},
            {"a_broken_body_is_answered_as_today", t_a_broken_body_is_answered_as_today},
            {"an_empty_version_header_answers_as_today", t_an_empty_version_header_answers_as_today},
            {"an_empty_method_header_answers_as_today", t_an_empty_method_header_answers_as_today},
            {"a_part_without_its_bit_is_refused", t_a_part_without_its_bit_is_refused},
            {"a_stored_header_value_past_the_bits_is_refused", t_a_stored_header_value_past_the_bits_is_refused},
            {"a_bit_with_an_empty_part_is_not_damage", t_a_bit_with_an_empty_part_is_not_damage})
