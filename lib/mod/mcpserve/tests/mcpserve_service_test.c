#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

static const char add_body[] = "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\","
                               "\"arguments\":{\"action\":\"add\",\"amount\":3}}}";
static const char show_body[] = "{\"jsonrpc\":\"2.0\",\"id\":8,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\","
                                "\"arguments\":{\"action\":\"show\"}}}";
static const char reader_email[] = "reader@service.test";
static const char member_email[] = "member@example.test";
static const menu_oracle_mode refused = {MENU_ORACLE_REFUSE, {0},
                                         "Refused: this service token may not use this action. Nothing changed."};
static const declare_table no_server = {.action_count = ENDPOINTS_ACTIONS_MAX};

static bench_http by_reader(uint64_t conn, const char *body) {
    bench_http http = mcpserve_bench_call(conn, NULL, body);
    http.check.identity = BENCH_IDENTITY_READER;
    return http;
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

CTEST_SUITE("mcpserve_service", {"a_listed_tool_is_sent", t_a_listed_tool_is_sent},
            {"a_tool_not_listed_is_refused", t_a_tool_not_listed_is_refused},
            {"a_reader_not_yet_in_the_people_list_is_not_parked", t_a_reader_not_yet_in_the_people_list_is_not_parked},
            {"without_a_list_every_call_is_refused", t_without_a_list_every_call_is_refused},
            {"a_person_is_not_held_to_the_list", t_a_person_is_not_held_to_the_list})
