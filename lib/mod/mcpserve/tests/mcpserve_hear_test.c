#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

enum { ANSWER_ROOM = 4096, IDENTITY_OTHER = 3, VERDICT_EXPIRED = 14, CLASS_STALE = 3 };

static const char initialize_body[] =
    "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-11-25\"}}";
static const char notice_body[] = "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}";
static const char list_body[] = "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\"}";
static const char add_body[] = "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\","
                               "\"arguments\":{\"action\":\"add\",\"amount\":3}}}";
static const char long_id_head[] = "{\"jsonrpc\":\"2.0\",\"id\":\"";
static const char long_id_tail[] = "\",\"method\":\"tools/call\",\"params\":{\"name\":\"tally\",\"arguments\":{\"action\":\"add\"}}}";
static const char reader_email[] = "reader@service.test";
static const char member_email[] = "member@example.test";
static const char other_text[] = "Refused: this service token is not allowed here.";
static const menu_oracle_mode admitted = {MENU_ORACLE_ADMIT, {0}, NULL};
static const menu_oracle_mode other_refused = {MENU_ORACLE_REFUSE, {0}, other_text};
static char long_id_body[ANSWER_ROOM];

static const char *const answered_bodies[] = {
    list_body,
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"ping\"}",
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"server/discover\"}",
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"resources/list\"}",
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"resources/read\",\"params\":{\"uri\":\"ui://lamp\"}}",
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"prompts/list\"}",
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"Initialize\"}",
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"\"}",
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"lamp\",\"arguments\":{\"action\":\"add\"}}}",
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"Tally\",\"arguments\":{\"action\":\"add\"}}}",
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"tally_add\",\"arguments\":{\"amount\":3}}}",
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"\",\"arguments\":{\"action\":\"add\"}}}",
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\",\"arguments\":{\"action\":\"Add\"}}}",
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\",\"arguments\":{\"action\":\"\"}}}",
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\",\"arguments\":{\"action\":\"add \"}}}",
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\",\"arguments\":{}}}",
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\",\"arguments\":[]}}",
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{}}",
    "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\"}",
    "{\"jsonrpc\":\"2.0\",\"id\":3}",
    "{\"jsonrpc\":\"1.0\",\"id\":3,\"method\":\"initialize\"}",
    "[]",
    "",
    "{\"jsonrpc\":\"2.0\",\"id\":",
};

enum { ANSWERED_BODIES = sizeof answered_bodies / sizeof answered_bodies[0] };

static bench_http by_service(uint64_t conn, uint8_t identity, const char *body) {
    bench_http http = mcpserve_bench_call(conn, NULL, body);
    http.check.identity = identity;
    return http;
}

static void open_with_list(ctest_t *test) {
    CHECK(test, mcpserve_bench_open());
    CHECK(test, bench_front(menu_reader_front(1)));
    CHECK_EQ_I64(test, bench_known(0, 3, reader_email), EVTEST_OK);
    CHECK_EQ_I64(test, bench_known(0, 41, member_email), EVTEST_OK);
}

static void check_nothing_asked(ctest_t *test) {
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_REQUEST_1) + mcpserve_bench_count(BENCH_REQUEST_2), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_PENDING) + mcpserve_bench_count(BENCH_ASK), 0);
    CHECK_EQ_U64(test, bench_used(), 0);
}

static void check_bare_403(ctest_t *test, const bench_http *http) {
    static const char bare[] = "HTTP/1.1 403 Forbidden\r\n";
    static char answer[ANSWER_ROOM];
    uint32_t bytes = 0;
    CHECK_EQ_I64(test, bench_step_http(http), EVTEST_OK);
    bytes = mcpserve_bench_answer(http->conn, answer, sizeof answer);
    CHECK(test, bytes > sizeof bare - 1u);
    CHECK_EQ_MEM(test, answer, sizeof bare - 1u, bare, sizeof bare - 1u);
    CHECK(test, memchr(answer, '{', bytes) == NULL);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND), 1);
    check_nothing_asked(test);
}

static void check_as_a_person_hears(ctest_t *test, const bench_http *http) {
    CHECK_EQ_I64(test, bench_step_http(http), EVTEST_OK);
    CHECK(test, bench_same_answer(http->conn, http, &admitted));
    check_nothing_asked(test);
}

static const char *body_with_long_id(void) {
    size_t head = sizeof long_id_head - 1u;
    size_t filler = MCPWRAP_ID_MAX + 1u;
    memcpy(long_id_body, long_id_head, head);
    memset(long_id_body + head, 'k', filler);
    memcpy(long_id_body + head + filler, long_id_tail, sizeof long_id_tail);
    return long_id_body;
}

static void t_the_reader_is_greeted_as_a_person_is(ctest_t *test) {
    static const uint8_t identities[3] = {BENCH_IDENTITY_READER, HTTP_IDENTITY_DESK, HTTP_IDENTITY_INBOX};
    open_with_list(test);
    for (uint32_t index = 0; index < 3u; index++) {
        bench_http hello = by_service(60u + index * 2u, identities[index], initialize_body);
        bench_http notice = by_service(61u + index * 2u, identities[index], notice_body);
        check_as_a_person_hears(test, &hello);
        check_as_a_person_hears(test, &notice);
    }
}

static void t_the_reader_hears_nothing_but_the_greeting(ctest_t *test) {
    static const uint8_t identities[3] = {BENCH_IDENTITY_READER, HTTP_IDENTITY_DESK, HTTP_IDENTITY_INBOX};
    open_with_list(test);
    for (uint32_t who = 0; who < 3u; who++) {
        for (uint32_t index = 0; index < ANSWERED_BODIES; index++) {
            bench_http http = by_service(100u + who * 40u + index, identities[who], answered_bodies[index]);
            check_bare_403(test, &http);
        }
    }
}

static void t_the_reader_hears_no_menu_in_another_protocol_version(ctest_t *test) {
    bench_http http = by_service(62, BENCH_IDENTITY_READER, list_body);
    open_with_list(test);
    http.version = "2026-07-28";
    check_bare_403(test, &http);
    http.version = "";
    check_bare_403(test, &http);
}

static void t_the_reader_with_a_long_id_hears_nothing(ctest_t *test) {
    bench_http http = by_service(63, BENCH_IDENTITY_READER, body_with_long_id());
    open_with_list(test);
    check_bare_403(test, &http);
}

static void t_another_service_token_hears_nothing(ctest_t *test) {
    bench_http hello = by_service(64, IDENTITY_OTHER, initialize_body);
    bench_http notice = by_service(65, IDENTITY_OTHER, notice_body);
    open_with_list(test);
    check_bare_403(test, &hello);
    check_bare_403(test, &notice);
    for (uint32_t index = 0; index < ANSWERED_BODIES; index++) {
        bench_http http = by_service(200u + index, IDENTITY_OTHER, answered_bodies[index]);
        check_bare_403(test, &http);
    }
}

static void t_another_service_token_calls_nothing(ctest_t *test) {
    bench_http http = by_service(66, IDENTITY_OTHER, add_body);
    open_with_list(test);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK(test, bench_same_answer(66, &http, &other_refused));
    check_nothing_asked(test);
}

static void t_a_person_hears_every_answer(ctest_t *test) {
    open_with_list(test);
    for (uint32_t index = 0; index < ANSWERED_BODIES; index++) {
        bench_http http = mcpserve_bench_call(300u + index, member_email, answered_bodies[index]);
        check_as_a_person_hears(test, &http);
    }
}

static void t_a_logged_or_expired_caller_hears_the_menu(ctest_t *test) {
    bench_http logged = by_service(67, BENCH_IDENTITY_READER, list_body);
    bench_http expired = by_service(68, 0, list_body);
    logged.check.mode = BENCH_MODE_LOG;
    expired.check.verdict = VERDICT_EXPIRED;
    expired.check.verdict_class = CLASS_STALE;
    open_with_list(test);
    check_as_a_person_hears(test, &logged);
    check_as_a_person_hears(test, &expired);
}

CTEST_SUITE("mcpserve_hear", {"the_reader_is_greeted_as_a_person_is", t_the_reader_is_greeted_as_a_person_is},
            {"the_reader_hears_nothing_but_the_greeting", t_the_reader_hears_nothing_but_the_greeting},
            {"the_reader_hears_no_menu_in_another_protocol_version", t_the_reader_hears_no_menu_in_another_protocol_version},
            {"the_reader_with_a_long_id_hears_nothing", t_the_reader_with_a_long_id_hears_nothing},
            {"another_service_token_hears_nothing", t_another_service_token_hears_nothing},
            {"another_service_token_calls_nothing", t_another_service_token_calls_nothing},
            {"a_person_hears_every_answer", t_a_person_hears_every_answer},
            {"a_logged_or_expired_caller_hears_the_menu", t_a_logged_or_expired_caller_hears_the_menu})
