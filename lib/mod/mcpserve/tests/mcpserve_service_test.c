#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

static const char add_body[] = "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\","
                               "\"arguments\":{\"action\":\"add\",\"amount\":3}}}";
static const char show_body[] = "{\"jsonrpc\":\"2.0\",\"id\":8,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\","
                                "\"arguments\":{\"action\":\"show\"}}}";
static const char ping_body[] = "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\",\"params\":{\"name\":\"kiosk\","
                                "\"arguments\":{\"action\":\"ping\"}}}";
static const char reader_email[] = "reader@service.test";
static const char member_email[] = "member@example.test";
static const menu_oracle_mode refused = {MENU_ORACLE_REFUSE, {0},
                                         "Refused: this service token may not use this action. Nothing changed."};
static const declare_table no_server = {.action_count = ENDPOINTS_ACTIONS_MAX};

static bench_http by_identity(uint64_t conn, uint8_t identity, const char *body) {
    bench_http http = mcpserve_bench_call(conn, NULL, body);
    http.check.identity = identity;
    return http;
}

static bench_http by_reader(uint64_t conn, const char *body) {
    return by_identity(conn, BENCH_IDENTITY_READER, body);
}

static void open_for_reader(ctest_t *test, const declare_table *front) {
    CHECK(test, mcpserve_bench_open());
    CHECK(test, bench_front(front));
}

static void check_only_refused(ctest_t *test, uint64_t conn, const bench_http *http) {
    CHECK_EQ_I64(test, bench_step_http(http), EVTEST_OK);
    CHECK(test, bench_same_answer(conn, http, &refused));
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND), 1);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_REQUEST_1) + mcpserve_bench_count(BENCH_REQUEST_2), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_PENDING) + mcpserve_bench_count(BENCH_ASK), 0);
    CHECK_EQ_U64(test, bench_used(), 0);
}

static void check_service_sent(ctest_t *test, uint8_t identity, const char *body, uint16_t tool) {
    bench_http http = by_identity(70u + identity, identity, body);
    call_request request;
    core_str_t args = {NULL, 0};
    open_for_reader(test, menu_services_front(1));
    CHECK_EQ_I64(test, bench_known(0, 3, reader_email), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK(test, bench_envelope(0, &request, &args));
    CHECK_EQ_U64(test, request.ticket.caller, identity);
    CHECK_EQ_U64(test, request.ticket.tool, tool);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND), 0);
}

static void t_a_listed_tool_is_sent(ctest_t *test) {
    bench_http http = by_reader(50, add_body);
    call_request request;
    core_str_t args = {NULL, 0};
    open_for_reader(test, menu_reader_front(1));
    CHECK_EQ_I64(test, bench_known(0, 3, reader_email), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK(test, bench_envelope(0, &request, &args));
    CHECK_EQ_U64(test, request.ticket.caller, CALL_CALLER_READER);
    CHECK_EQ_U64(test, request.ticket.tool, menu_tool_of(MENU_TALLY_ADD)->row);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND), 0);
}

static void t_each_service_is_sent_only_for_its_own_tool(ctest_t *test) {
    static const char *const bodies[3] = {add_body, show_body, ping_body};
    static const uint8_t callers[3] = {CALL_CALLER_READER, CALL_CALLER_DESK, CALL_CALLER_INBOX};
    static const uint16_t tools[3] = {0, 1, 0};
    for (uint8_t own = 0; own < 3u; own++) {
        check_service_sent(test, callers[own], bodies[own], tools[own]);
        for (uint8_t other = 0; other < 3u; other++) {
            bench_http http;
            if (other == own) continue;
            http = by_identity(80u + own * 4u + other, callers[own], bodies[other]);
            open_for_reader(test, menu_services_front(1));
            CHECK_EQ_I64(test, bench_known(0, 3, reader_email), EVTEST_OK);
            check_only_refused(test, http.conn, &http);
        }
    }
}

static void check_parked_service(ctest_t *test, uint8_t caller, const char *body, const char *name) {
    bench_http http = by_identity(90u + caller, caller, body);
    bench_record ask;
    caller_ask fixed;
    call_request request;
    core_str_t args = {NULL, 0};
    open_for_reader(test, menu_services_front(1));
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK(test, bench_nth(BENCH_ASK, 0, &ask));
    memcpy(&fixed, ask.payload, sizeof fixed);
    CHECK_EQ_U64(test, fixed.reader, 1);
    CHECK_EQ_MEM(test, ask.payload + sizeof fixed + fixed.email_bytes, fixed.name_bytes, name, strlen(name));
    CHECK_EQ_I64(test, bench_known(http.conn, 3, reader_email), EVTEST_OK);
    CHECK(test, bench_envelope(0, &request, &args));
    CHECK_EQ_U64(test, request.ticket.caller, caller);
}

static void t_each_parked_service_keeps_its_caller_and_name(ctest_t *test) {
    check_parked_service(test, CALL_CALLER_READER, add_body, "Invoice reader");
    check_parked_service(test, CALL_CALLER_DESK, show_body, "Desk worker");
    check_parked_service(test, CALL_CALLER_INBOX, ping_body, "Inbox worker");
}

static void t_a_tool_not_listed_is_refused(ctest_t *test) {
    bench_http http = by_reader(51, show_body);
    open_for_reader(test, menu_reader_front(1));
    CHECK_EQ_I64(test, bench_known(0, 3, reader_email), EVTEST_OK);
    check_only_refused(test, 51, &http);
}

static void t_a_reader_not_yet_in_the_people_list_is_not_parked(ctest_t *test) {
    bench_http http = by_reader(52, show_body);
    open_for_reader(test, menu_reader_front(1));
    check_only_refused(test, 52, &http);
}

static void t_without_a_list_every_call_is_refused(ctest_t *test) {
    bench_http http = by_reader(53, add_body);
    open_for_reader(test, &no_server);
    CHECK_EQ_I64(test, bench_known(0, 3, reader_email), EVTEST_OK);
    check_only_refused(test, 53, &http);
}

static void t_a_person_is_not_held_to_the_list(ctest_t *test) {
    bench_http http = mcpserve_bench_call(54, member_email, show_body);
    open_for_reader(test, menu_reader_front(1));
    CHECK_EQ_I64(test, bench_known(0, 41, member_email), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_REQUEST_2), 1);
}

static void t_an_audited_refusal_tool_goes_to_its_system_for_each_service(ctest_t *test) {
    static const uint8_t callers[3] = {CALL_CALLER_READER, CALL_CALLER_DESK, CALL_CALLER_INBOX};
    for (uint8_t index = 0; index < 3u; index++) {
        bench_http http = by_identity(120u + callers[index], callers[index], show_body);
        call_request request;
        core_str_t args = {NULL, 0};
        open_for_reader(test, menu_refusing_front(1));
        CHECK_EQ_I64(test, bench_known(0, 3, reader_email), EVTEST_OK);
        CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
        CHECK(test, bench_envelope(0, &request, &args));
        CHECK_EQ_U64(test, request.ticket.caller, callers[index]);
        CHECK_EQ_U64(test, request.ticket.tool, menu_tool_of(MENU_TALLY_SHOW)->row);
        CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND), 0);
    }
}

static void t_a_parked_audited_refusal_tool_resumes_for_the_reader(ctest_t *test) {
    bench_http http = by_reader(130, show_body);
    call_request request;
    core_str_t args = {NULL, 0};
    open_for_reader(test, menu_refusing_front(1));
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_ASK), 1);
    CHECK_EQ_I64(test, bench_known(http.conn, 3, reader_email), EVTEST_OK);
    CHECK(test, bench_envelope(0, &request, &args));
    CHECK_EQ_U64(test, request.ticket.caller, CALL_CALLER_READER);
    CHECK_EQ_U64(test, request.ticket.tool, menu_tool_of(MENU_TALLY_SHOW)->row);
}

CTEST_SUITE("mcpserve_service", {"a_listed_tool_is_sent", t_a_listed_tool_is_sent},
            {"each_service_is_sent_only_for_its_own_tool", t_each_service_is_sent_only_for_its_own_tool},
            {"each_parked_service_keeps_its_caller_and_name", t_each_parked_service_keeps_its_caller_and_name},
            {"a_tool_not_listed_is_refused", t_a_tool_not_listed_is_refused},
            {"a_reader_not_yet_in_the_people_list_is_not_parked", t_a_reader_not_yet_in_the_people_list_is_not_parked},
            {"without_a_list_every_call_is_refused", t_without_a_list_every_call_is_refused},
            {"a_person_is_not_held_to_the_list", t_a_person_is_not_held_to_the_list},
            {"an_audited_refusal_tool_goes_to_its_system_for_each_service",
             t_an_audited_refusal_tool_goes_to_its_system_for_each_service},
            {"a_parked_audited_refusal_tool_resumes_for_the_reader",
             t_a_parked_audited_refusal_tool_resumes_for_the_reader})
