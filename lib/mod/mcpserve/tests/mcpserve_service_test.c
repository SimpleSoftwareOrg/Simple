#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

enum { DESK = 4, INBOX = 5, PERSON_DESK = 14, PERSON_INBOX = 15 };

static const char add_body[] = "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\","
                               "\"arguments\":{\"action\":\"add\",\"amount\":3}}}";
static const char show_body[] = "{\"jsonrpc\":\"2.0\",\"id\":8,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\","
                                "\"arguments\":{\"action\":\"show\"}}}";
static const char ping_body[] = "{\"jsonrpc\":\"2.0\",\"id\":\"p-1\",\"method\":\"tools/call\",\"params\":{\"name\":\"kiosk\","
                                "\"arguments\":{\"action\":\"ping\"}}}";
static const char desk_email[] = "desk@service.test";
static const char inbox_email[] = "inbox@service.test";
static const char not_listed[] = "Refused: this service token may not use this action. Nothing changed.";
static const char not_known[] = "Refused: this service token is not allowed here.";
static const char *const desk_tools[] = {"tally_add"};
static const char *const inbox_tools[] = {"kiosk_ping"};
static const declare_service services[] = {
    {.email = desk_email, .tools = desk_tools, .identity = DESK, .tool_count = 1},
    {.email = inbox_email, .tools = inbox_tools, .identity = INBOX, .tool_count = 1}};
static const declare_server server = {.name = "bench", .services = services, .service_count = 2};
static const declare_table front = {.action_count = ENDPOINTS_ACTIONS_MAX, .server = &server};

static bench_http by_service(uint64_t conn, uint8_t identity, const char *body) {
    bench_http http = mcpserve_bench_call(conn, NULL, body);
    http.check.identity = identity;
    return http;
}

static void open_front(ctest_t *test) {
    CHECK(test, mcpserve_bench_open());
    CHECK(test, bench_front(&front));
}

static void check_only_refused(ctest_t *test, const bench_http *http, const char *refusal) {
    CHECK_EQ_I64(test, bench_step_http(http), EVTEST_OK);
    CHECK(test, mcpserve_bench_answer_has(http->conn, refusal));
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_SEND), 1);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_REQUEST_1) + mcpserve_bench_count(BENCH_REQUEST_2), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_PENDING) + mcpserve_bench_count(BENCH_ASK), 0);
    CHECK_EQ_U64(test, bench_used(), 0);
}

static void check_sent_as(ctest_t *test, uint32_t person, uint8_t caller) {
    call_request request = {0};
    core_str_t args = {NULL, 0};
    CHECK(test, bench_envelope(0, &request, &args));
    CHECK_EQ_U64(test, request.ticket.person, person);
    CHECK_EQ_U64(test, request.ticket.caller, caller);
}

static void t_a_worker_is_sent_with_its_own_class(ctest_t *test) {
    bench_http desk = by_service(50, DESK, add_body);
    bench_http inbox = by_service(51, INBOX, ping_body);
    open_front(test);
    CHECK_EQ_I64(test, bench_known(0, PERSON_DESK, desk_email), EVTEST_OK);
    CHECK_EQ_I64(test, bench_known(0, PERSON_INBOX, inbox_email), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&desk), EVTEST_OK);
    check_sent_as(test, PERSON_DESK, DESK);
    CHECK_EQ_U64(test, bench_call_of(50)->pending.reader, 1);
    CHECK_EQ_I64(test, bench_step_http(&inbox), EVTEST_OK);
    check_sent_as(test, PERSON_INBOX, INBOX);
}

static void t_a_worker_may_not_call_a_tool_off_its_list(ctest_t *test) {
    bench_http desk_shows = by_service(52, DESK, show_body);
    bench_http desk_pings = by_service(53, DESK, ping_body);
    bench_http inbox_adds = by_service(54, INBOX, add_body);
    open_front(test);
    CHECK_EQ_I64(test, bench_known(0, PERSON_DESK, desk_email), EVTEST_OK);
    check_only_refused(test, &desk_shows, not_listed);
    check_only_refused(test, &desk_pings, not_listed);
    check_only_refused(test, &inbox_adds, not_listed);
}

static void t_without_its_row_a_worker_is_refused(ctest_t *test) {
    bench_http desk = by_service(55, DESK, add_body);
    bench_http inbox = by_service(56, INBOX, ping_body);
    CHECK(test, mcpserve_bench_open());
    check_only_refused(test, &desk, not_known);
    check_only_refused(test, &inbox, not_known);
}

static void t_the_reader_is_not_held_to_a_workers_list(ctest_t *test) {
    bench_http http = by_service(57, BENCH_IDENTITY_READER, show_body);
    open_front(test);
    CHECK_EQ_I64(test, bench_known(0, 3, "reader@service.test"), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    check_sent_as(test, 3, CALL_CALLER_READER);
}

static void t_a_person_may_not_use_a_workers_address(ctest_t *test) {
    static const char reserved[] = "Refused: this sign-in email is reserved for a service.";
    bench_http desk = mcpserve_bench_call(58, "Desk@Service.test", add_body);
    bench_http inbox = mcpserve_bench_call(59, inbox_email, ping_body);
    open_front(test);
    check_only_refused(test, &desk, reserved);
    check_only_refused(test, &inbox, reserved);
}

static void check_asked_as(ctest_t *test, const char *email, const char *name) {
    bench_record ask;
    caller_ask fixed;
    CHECK(test, bench_nth(BENCH_ASK, 0, &ask));
    memcpy(&fixed, ask.payload, sizeof fixed);
    CHECK_EQ_U64(test, fixed.reader, 1);
    CHECK_EQ_MEM(test, ask.payload + sizeof fixed, fixed.email_bytes, email, strlen(email));
    CHECK_EQ_MEM(test, ask.payload + sizeof fixed + fixed.email_bytes, fixed.name_bytes, name, strlen(name));
}

static void t_a_new_worker_is_asked_by_name_and_sent_with_its_class(ctest_t *test) {
    bench_http desk = by_service(60, DESK, add_body);
    bench_http inbox = by_service(61, INBOX, ping_body);
    bench_http reader = by_service(62, BENCH_IDENTITY_READER, ping_body);
    open_front(test);
    CHECK_EQ_I64(test, bench_step_http(&desk), EVTEST_OK);
    check_asked_as(test, desk_email, "Desk worker");
    CHECK_EQ_I64(test, bench_known(60, PERSON_DESK, desk_email), EVTEST_OK);
    check_sent_as(test, PERSON_DESK, DESK);
    CHECK_EQ_I64(test, bench_step_http(&inbox), EVTEST_OK);
    check_asked_as(test, inbox_email, "Inbox worker");
    CHECK_EQ_I64(test, bench_known(61, PERSON_INBOX, inbox_email), EVTEST_OK);
    check_sent_as(test, PERSON_INBOX, INBOX);
    CHECK_EQ_I64(test, bench_step_http(&reader), EVTEST_OK);
    check_asked_as(test, "reader@service.test", "Invoice reader");
    CHECK_EQ_I64(test, bench_known(62, 3, "reader@service.test"), EVTEST_OK);
    check_sent_as(test, 3, CALL_CALLER_READER);
}

CTEST_SUITE("mcpserve_service",
            {"a_worker_is_sent_with_its_own_class", t_a_worker_is_sent_with_its_own_class},
            {"a_worker_may_not_call_a_tool_off_its_list", t_a_worker_may_not_call_a_tool_off_its_list},
            {"without_its_row_a_worker_is_refused", t_without_its_row_a_worker_is_refused},
            {"the_reader_is_not_held_to_a_workers_list", t_the_reader_is_not_held_to_a_workers_list},
            {"a_person_may_not_use_a_workers_address", t_a_person_may_not_use_a_workers_address},
            {"a_new_worker_is_asked_by_name_and_sent_with_its_class",
             t_a_new_worker_is_asked_by_name_and_sent_with_its_class})
