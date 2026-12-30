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

static unsigned char raw_record[MCPSERVE_PENDING_BYTES + 512];
static unsigned char http_record[4096];

static void check_parked_service(ctest_t *test, uint8_t caller, const char *body, const char *name) {
    bench_http http = by_identity(90u + caller, caller, body);
    bench_record ask;
    caller_ask fixed;
    call_request request;
    core_str_t args = {NULL, 0};
    open_for_reader(test, menu_services_front(1));
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK_EQ_U64(test, bench_call_of(http.conn)->pending.reader, 1);
    CHECK_EQ_U64(test, bench_call_of(http.conn)->caller, caller);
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

static void check_ask_name(ctest_t *test, uint64_t conn, const char *name) {
    bench_record ask;
    caller_ask fixed;
    CHECK(test, bench_nth(BENCH_ASK, 0, &ask));
    memcpy(&fixed, ask.payload, sizeof fixed);
    CHECK_EQ_U64(test, fixed.conn, conn);
    CHECK_EQ_U64(test, fixed.reader, 1);
    CHECK_EQ_MEM(test, ask.payload + sizeof fixed + fixed.email_bytes, fixed.name_bytes, name, strlen(name));
}

static void check_resumed_refused(ctest_t *test, uint64_t conn) {
    bench_record record;
    mcpserve_resumed resumed;
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_REQUEST_1) + mcpserve_bench_count(BENCH_REQUEST_2), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_RESUMED), 1);
    CHECK(test, bench_nth(BENCH_RESUMED, 0, &record));
    memcpy(&resumed, record.payload, sizeof resumed);
    CHECK_EQ_U64(test, resumed.conn, conn);
    CHECK_EQ_U64(test, resumed.outcome, MCPSERVE_RESUMED_REFUSED);
}

static const declare_table *moved_to_desk_front(void) {
    static const char *const desk_tools[] = {"tally_add", "tally_show"};
    static const char *const inbox_tools[] = {"kiosk_ping"};
    static const declare_server server = {.name = "invented-front", .service_email = "reader@service.test",
                                          .desk_tools = desk_tools, .inbox_tools = inbox_tools, .has_directory = 1,
                                          .desk_tool_count = 2, .inbox_tool_count = 1};
    static const declare_table front = {.action_count = ENDPOINTS_ACTIONS_MAX, .server = &server};
    return &front;
}

static const declare_table *no_desk_front(void) {
    static const char *const reader_tools[] = {"tally_add"};
    static const char *const inbox_tools[] = {"kiosk_ping"};
    static const declare_server server = {.name = "invented-front", .service_email = "reader@service.test",
                                          .service_tools = reader_tools, .inbox_tools = inbox_tools, .has_directory = 1,
                                          .service_tool_count = 1, .inbox_tool_count = 1};
    static const declare_table front = {.action_count = ENDPOINTS_ACTIONS_MAX, .server = &server};
    return &front;
}

static void t_a_parked_audited_refusal_tool_resumes_for_desk_and_inbox(ctest_t *test) {
    static const uint8_t callers[2] = {CALL_CALLER_DESK, CALL_CALLER_INBOX};
    static const char *const names[2] = {"Desk worker", "Inbox worker"};
    for (uint8_t index = 0; index < 2u; index++) {
        bench_http http = by_identity(131u + index, callers[index], show_body);
        call_request request;
        core_str_t args = {NULL, 0};
        open_for_reader(test, menu_refusing_front(1));
        CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
        CHECK_EQ_U64(test, bench_call_of(http.conn)->pending.reader, 1);
        CHECK_EQ_U64(test, bench_call_of(http.conn)->caller, callers[index]);
        check_ask_name(test, http.conn, names[index]);
        CHECK_EQ_I64(test, bench_known(http.conn, 3, reader_email), EVTEST_OK);
        CHECK(test, bench_envelope(0, &request, &args));
        CHECK_EQ_U64(test, request.ticket.caller, callers[index]);
        CHECK_EQ_U64(test, request.ticket.tool, menu_tool_of(MENU_TALLY_SHOW)->row);
    }
}

static void t_a_parked_service_refuses_after_its_tool_moves(ctest_t *test) {
    bench_http http = by_reader(134, add_body);
    open_for_reader(test, menu_services_front(1));
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK(test, bench_front(moved_to_desk_front()));
    CHECK_EQ_I64(test, bench_known(http.conn, 3, reader_email), EVTEST_OK);
    CHECK(test, bench_same_answer(http.conn, &http, &refused));
    check_resumed_refused(test, http.conn);
}

static void t_a_parked_service_refuses_after_its_tool_is_removed(ctest_t *test) {
    bench_http http = by_identity(135, CALL_CALLER_DESK, show_body);
    open_for_reader(test, menu_services_front(1));
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK(test, bench_front(no_desk_front()));
    CHECK_EQ_I64(test, bench_known(http.conn, 3, reader_email), EVTEST_OK);
    CHECK(test, bench_same_answer(http.conn, &http, &refused));
    check_resumed_refused(test, http.conn);
}

static void t_a_parked_service_on_removed_audited_refusal_is_refused(ctest_t *test) {
    bench_http http = by_identity(136, CALL_CALLER_INBOX, show_body);
    open_for_reader(test, menu_refusing_front(1));
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK(test, bench_front(menu_services_front(1)));
    CHECK_EQ_I64(test, bench_known(http.conn, 3, reader_email), EVTEST_OK);
    CHECK(test, bench_same_answer(http.conn, &http, &refused));
    check_resumed_refused(test, http.conn);
}

static void t_known_still_asks_and_answers_a_disallowed_parked_service_call(ctest_t *test) {
    bench_http first = by_identity(140, CALL_CALLER_READER, add_body);
    bench_http second = by_identity(141, CALL_CALLER_DESK, show_body);
    bench_http third = by_identity(142, CALL_CALLER_INBOX, ping_body);
    call_request request;
    core_str_t args = {NULL, 0};
    open_for_reader(test, menu_services_front(1));
    CHECK_EQ_I64(test, bench_step_http(&first), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&second), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&third), EVTEST_OK);
    CHECK(test, bench_front(no_desk_front()));
    CHECK_EQ_I64(test, bench_known(first.conn, 3, reader_email), EVTEST_OK);
    CHECK(test, bench_envelope(0, &request, &args) && request.ticket.caller == CALL_CALLER_READER);
    check_ask_name(test, second.conn, "Desk worker");
    CHECK_EQ_I64(test, bench_known(second.conn, 3, reader_email), EVTEST_OK);
    CHECK(test, bench_same_answer(second.conn, &second, &refused));
    check_resumed_refused(test, second.conn);
    check_ask_name(test, third.conn, "Inbox worker");
    CHECK_EQ_I64(test, bench_known(third.conn, 3, reader_email), EVTEST_OK);
    CHECK(test, bench_envelope(0, &request, &args) && request.ticket.caller == CALL_CALLER_INBOX);
}

static void t_a_tick_also_answers_a_disallowed_parked_service_call(ctest_t *test) {
    bench_http first = by_identity(150, CALL_CALLER_READER, add_body);
    bench_http second = by_identity(151, CALL_CALLER_DESK, show_body);
    call_request request;
    core_str_t args = {NULL, 0};
    open_for_reader(test, menu_services_front(1));
    CHECK_EQ_I64(test, bench_step_http(&first), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&second), EVTEST_OK);
    CHECK(test, bench_front(no_desk_front()));
    CHECK_EQ_I64(test, bench_known(first.conn, 3, reader_email), EVTEST_OK);
    CHECK(test, bench_envelope(0, &request, &args) && request.ticket.caller == CALL_CALLER_READER);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, bench_t0 + BENCH_SECOND), EVTEST_OK);
    CHECK(test, bench_same_answer(second.conn, &second, &refused));
    check_resumed_refused(test, second.conn);
}

static void fold_received_log(uint64_t seq, uint64_t conn, uint8_t identity) {
    bench_http http = by_identity(conn, identity, add_body);
    uint32_t length = bench_pack(&http, http_record, sizeof http_record);
    ev_head head = {.len = length, .kind = BENCH_RECEIVED, .seq = seq, .cause = 0, .time_us = bench_t0};
    evstep_fold(&mcpserve_bench_kit()->bench.plan, 0, &head, http_record);
}

static void fold_pending_log(uint64_t seq, uint64_t cause, uint64_t conn) {
    static const char args_text[] = "{\"amount\":3}";
    mcpserve_pending pending;
    clock_wake wake = {.after_s = 1, .from_s = 0};
    ev_head head;
    uint32_t place = sizeof pending;
    memset(&pending, 0, sizeof pending);
    pending.conn = conn;
    pending.state = MCPSERVE_PARKED;
    pending.reader = 1;
    pending.id_bytes = 1;
    pending.email_bytes = (uint16_t)(sizeof reader_email - 1u);
    pending.args_bytes = (uint32_t)(sizeof args_text - 1u);
    memcpy(raw_record, &pending, sizeof pending);
    raw_record[place++] = '7';
    memcpy(raw_record + place, reader_email, pending.email_bytes);
    place += pending.email_bytes;
    memcpy(raw_record + place, args_text, pending.args_bytes);
    place += pending.args_bytes;
    head = (ev_head){.len = place, .kind = BENCH_PENDING, .seq = seq, .cause = cause, .time_us = bench_t0};
    evstep_fold(&mcpserve_bench_kit()->bench.plan, 0, &head, raw_record);
    memcpy(raw_record, &wake, sizeof wake);
    head = (ev_head){.len = sizeof wake, .kind = BENCH_WAKE, .seq = seq + 1u, .cause = cause, .time_us = bench_t0};
    evstep_fold(&mcpserve_bench_kit()->bench.plan, 0, &head, raw_record);
}

static void t_a_parked_service_keeps_its_caller_across_a_restart(ctest_t *test) {
    static const uint8_t callers[3] = {CALL_CALLER_READER, CALL_CALLER_DESK, CALL_CALLER_INBOX};
    static const char *const bodies[3] = {add_body, show_body, ping_body};
    for (uint8_t index = 0; index < 3u; index++) {
        bench_http http = by_identity(160u + index, callers[index], bodies[index]);
        call_request request;
        core_str_t args = {NULL, 0};
        open_for_reader(test, menu_services_front(1));
        CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
        CHECK_EQ_I64(test, evtest_kit_refold(mcpserve_bench_kit()), EVTEST_OK);
        CHECK_EQ_U64(test, bench_call_of(http.conn)->pending.reader, 1);
        CHECK_EQ_U64(test, bench_call_of(http.conn)->caller, callers[index]);
        CHECK_EQ_I64(test, bench_known(http.conn, 3, reader_email), EVTEST_OK);
        CHECK(test, bench_envelope(0, &request, &args));
        CHECK_EQ_U64(test, request.ticket.caller, callers[index]);
    }
}

static void t_two_parked_services_keep_each_their_own(ctest_t *test) {
    bench_http first = by_identity(164, CALL_CALLER_DESK, show_body);
    bench_http second = by_identity(165, CALL_CALLER_INBOX, ping_body);
    call_request request;
    core_str_t args = {NULL, 0};
    open_for_reader(test, menu_services_front(1));
    CHECK_EQ_I64(test, bench_step_http(&first), EVTEST_OK);
    CHECK_EQ_I64(test, bench_step_http(&second), EVTEST_OK);
    CHECK_EQ_U64(test, bench_call_of(first.conn)->caller, CALL_CALLER_DESK);
    CHECK_EQ_U64(test, bench_call_of(second.conn)->caller, CALL_CALLER_INBOX);
    CHECK_EQ_I64(test, evtest_kit_refold(mcpserve_bench_kit()), EVTEST_OK);
    CHECK_EQ_U64(test, bench_call_of(first.conn)->caller, CALL_CALLER_DESK);
    CHECK_EQ_U64(test, bench_call_of(second.conn)->caller, CALL_CALLER_INBOX);
    CHECK_EQ_I64(test, bench_known(first.conn, 3, reader_email), EVTEST_OK);
    CHECK(test, bench_envelope(0, &request, &args) && request.ticket.caller == CALL_CALLER_DESK);
    check_ask_name(test, second.conn, "Inbox worker");
    CHECK_EQ_I64(test, bench_known(second.conn, 3, reader_email), EVTEST_OK);
    CHECK(test, bench_envelope(0, &request, &args) && request.ticket.caller == CALL_CALLER_INBOX);
}

static void t_an_old_log_parked_reader_call_reads_as_before(ctest_t *test) {
    call_request request;
    core_str_t args = {NULL, 0};
    open_for_reader(test, menu_services_front(1));
    fold_received_log(10, 170, CALL_CALLER_READER);
    fold_pending_log(11, 10, 170);
    CHECK_EQ_U64(test, bench_call_of(170)->pending.reader, 1);
    CHECK_EQ_U64(test, bench_call_of(170)->caller, CALL_CALLER_READER);
    CHECK_EQ_I64(test, bench_known(170, 3, reader_email), EVTEST_OK);
    CHECK(test, bench_envelope(0, &request, &args));
    CHECK_EQ_U64(test, request.ticket.caller, CALL_CALLER_READER);
    CHECK_EQ_U64(test, request.ticket.tool, menu_tool_of(MENU_TALLY_ADD)->row);
}

static void check_unmatched_refused(ctest_t *test, uint64_t conn, uint8_t mode) {
    bench_http http = by_reader(conn, add_body);
    open_for_reader(test, menu_services_front(1));
    if (mode == 0u) fold_pending_log(11, 0, conn);
    if (mode == 1u) {
        fold_received_log(10, conn + 1u, CALL_CALLER_DESK);
        fold_pending_log(11, 10, conn);
    }
    if (mode == 2u) {
        fold_received_log(10, conn, 3);
        fold_pending_log(11, 10, conn);
    }
    if (mode == 3u) {
        fold_received_log(10, conn, CALL_CALLER_DESK);
        fold_received_log(11, conn + 5u, CALL_CALLER_INBOX);
        fold_pending_log(12, 10, conn);
    }
    CHECK_EQ_U64(test, bench_call_of(conn)->pending.reader, 1);
    CHECK_EQ_U64(test, bench_call_of(conn)->caller, 0);
    CHECK_EQ_I64(test, bench_known(conn, 3, reader_email), EVTEST_OK);
    CHECK(test, bench_same_answer(conn, &http, &refused));
    check_resumed_refused(test, conn);
}

static void t_unmatched_or_unknown_parked_service_is_refused(ctest_t *test) {
    for (uint8_t mode = 0; mode < 4u; mode++) check_unmatched_refused(test, 172u + mode, mode);
}

static void t_unknown_queued_service_skips_ask_and_refuses_on_tick(ctest_t *test) {
    bench_http first = by_reader(180, add_body);
    bench_http second = by_reader(181, add_body);
    call_request request;
    core_str_t args = {NULL, 0};
    open_for_reader(test, menu_services_front(1));
    CHECK_EQ_I64(test, bench_step_http(&first), EVTEST_OK);
    fold_pending_log(50, 0, second.conn);
    CHECK_EQ_I64(test, bench_known(first.conn, 3, reader_email), EVTEST_OK);
    CHECK(test, bench_envelope(0, &request, &args) && request.ticket.caller == CALL_CALLER_READER);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_ASK), 0);
    CHECK_EQ_I64(test, mcpserve_bench_tick(0, bench_t0 + BENCH_SECOND), EVTEST_OK);
    CHECK(test, bench_same_answer(second.conn, &second, &refused));
    check_resumed_refused(test, second.conn);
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
             t_a_parked_audited_refusal_tool_resumes_for_the_reader},
            {"a_parked_audited_refusal_tool_resumes_for_desk_and_inbox",
             t_a_parked_audited_refusal_tool_resumes_for_desk_and_inbox},
            {"a_parked_service_refuses_after_its_tool_moves", t_a_parked_service_refuses_after_its_tool_moves},
            {"a_parked_service_refuses_after_its_tool_is_removed", t_a_parked_service_refuses_after_its_tool_is_removed},
            {"a_parked_service_on_removed_audited_refusal_is_refused",
             t_a_parked_service_on_removed_audited_refusal_is_refused},
            {"known_still_asks_and_answers_a_disallowed_parked_service_call",
             t_known_still_asks_and_answers_a_disallowed_parked_service_call},
            {"a_tick_also_answers_a_disallowed_parked_service_call",
             t_a_tick_also_answers_a_disallowed_parked_service_call},
            {"a_parked_service_keeps_its_caller_across_a_restart",
             t_a_parked_service_keeps_its_caller_across_a_restart},
            {"two_parked_services_keep_each_their_own", t_two_parked_services_keep_each_their_own},
            {"an_old_log_parked_reader_call_reads_as_before", t_an_old_log_parked_reader_call_reads_as_before},
            {"unmatched_or_unknown_parked_service_is_refused", t_unmatched_or_unknown_parked_service_is_refused},
            {"unknown_queued_service_skips_ask_and_refuses_on_tick",
             t_unknown_queued_service_skips_ask_and_refuses_on_tick})
