#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/hostsim/tests/fixture.h"

enum { HOSTSIM_WIRE_ROOM = 1024, HOSTSIM_WIRE_BUDGET_MS = 10000 };

static unsigned char hostsim_wire_room[HOSTSIM_WIRE_ROOM];
static unsigned char hostsim_wire_sent_bytes[HOSTSIM_WIRE_ROOM];

static hostsim_answer hostsim_wire_answer(void) {
    return (hostsim_answer){.host = core_str_from_cstr("api.example.net"), .path = core_str_from_cstr("/v1/items"),
                            .body = core_str_from_cstr("{}"), .status = 200, .outcome = HTTPS_ANSWERED, .exchanged = 1};
}

static https_wire hostsim_wire_request(uint8_t count) {
    https_wire wire = {.method = core_str_from_cstr("GET"), .host = core_str_from_cstr("api.example.net"),
                       .path = core_str_from_cstr("/v1/items"), .header_count = count};
    wire.header_names[0] = core_str_from_cstr("MCP-Protocol-Version");
    wire.header_values[0] = core_str_from_cstr("2026-07-28");
    wire.header_names[1] = core_str_from_cstr("Mcp-Method");
    wire.header_values[1] = core_str_from_cstr("tools/call");
    wire.header_names[2] = core_str_from_cstr("Mcp-Name");
    wire.header_values[2] = core_str_from_cstr("posting");
    wire.header_names[3] = core_str_from_cstr("X-Empty");
    wire.header_values[3] = core_str_from_cstr("");
    return wire;
}

static void hostsim_wire_exchange(const https_wire *wire) {
    https_exchange exchange = {.wire = wire, .deadline_ms = hostsim_now(&fix_sim) + HOSTSIM_WIRE_BUDGET_MS,
                               .answer = hostsim_wire_room, .capacity = sizeof hostsim_wire_room};
    root_asked asked = {.exchange = &exchange};
    https_reply reply;
    asked.reply = &reply;
    (void)fix_sim.world.transport.exchange(fix_sim.world.transport.context, &asked);
}

static void t_watch_sent_records_extra_header_pairs_in_order(ctest_t *test) {
    hostsim_answer answer = hostsim_wire_answer();
    static hostsim_wire_copy copy;
    static https_wire sent;
    static https_wire wire;
    copy = (hostsim_wire_copy){.bytes = hostsim_wire_sent_bytes, .capacity = sizeof hostsim_wire_sent_bytes};
    CHECK(test, fix_init());
    CHECK_EQ_U64(test, hostsim_rule_add(&fix_sim, &answer), 1);
    hostsim_watch_sent(&fix_sim, &copy);
    wire = hostsim_wire_request(4);
    hostsim_wire_exchange(&wire);
    CHECK(test, hostsim_last_wire(&copy, &sent));
    CHECK_EQ_U64(test, sent.header_count, 4);
    CHECK(test, core_str_eq(sent.header_names[0], core_str_from_cstr("MCP-Protocol-Version")));
    CHECK(test, core_str_eq(sent.header_values[0], core_str_from_cstr("2026-07-28")));
    CHECK(test, core_str_eq(sent.header_names[1], core_str_from_cstr("Mcp-Method")));
    CHECK(test, core_str_eq(sent.header_values[1], core_str_from_cstr("tools/call")));
    CHECK(test, core_str_eq(sent.header_names[2], core_str_from_cstr("Mcp-Name")));
    CHECK(test, core_str_eq(sent.header_values[2], core_str_from_cstr("posting")));
    CHECK(test, core_str_eq(sent.header_names[3], core_str_from_cstr("X-Empty")));
    CHECK_EQ_U64(test, sent.header_values[3].len, 0);
}

static void t_watch_sent_without_extra_headers_has_none(ctest_t *test) {
    hostsim_answer answer = hostsim_wire_answer();
    static hostsim_wire_copy copy;
    static https_wire sent;
    static https_wire wire;
    copy = (hostsim_wire_copy){.bytes = hostsim_wire_sent_bytes, .capacity = sizeof hostsim_wire_sent_bytes};
    wire = hostsim_wire_request(0);
    CHECK(test, fix_init());
    CHECK_EQ_U64(test, hostsim_rule_add(&fix_sim, &answer), 1);
    hostsim_watch_sent(&fix_sim, &copy);
    hostsim_wire_exchange(&wire);
    CHECK(test, hostsim_last_wire(&copy, &sent));
    CHECK_EQ_U64(test, sent.header_count, 0);
}

static void t_watch_sent_flags_a_copy_too_small_for_headers(ctest_t *test) {
    hostsim_answer answer = hostsim_wire_answer();
    static unsigned char tiny[HOSTSIM_WIRE_ROOM];
    static hostsim_wire_copy copy;
    static https_wire sent;
    static https_wire wire;
    copy = (hostsim_wire_copy){.bytes = tiny, .capacity = 40};
    wire = hostsim_wire_request(4);
    CHECK(test, fix_init());
    CHECK_EQ_U64(test, hostsim_rule_add(&fix_sim, &answer), 1);
    hostsim_watch_sent(&fix_sim, &copy);
    hostsim_wire_exchange(&wire);
    CHECK(test, copy.recorded);
    CHECK(test, copy.truncated);
    CHECK(test, !hostsim_last_wire(&copy, &sent));
}

static void t_watch_sent_records_the_final_path(ctest_t *test) {
    hostsim_answer answer = hostsim_wire_answer();
    static unsigned char sent_bytes[128];
    static hostsim_wire_copy copy;
    static https_wire wire;
    static https_wire sent;
    copy = (hostsim_wire_copy){.bytes = sent_bytes, .capacity = sizeof sent_bytes};
    CHECK(test, fix_init());
    answer.path = core_str_from_cstr("/v4/acme/reviews/member-9Qz/reply");
    CHECK_EQ_U64(test, hostsim_rule_add(&fix_sim, &answer), 1);
    hostsim_watch_sent(&fix_sim, &copy);
    wire = hostsim_wire_request(0);
    wire.method = core_str_from_cstr("PUT");
    wire.path = answer.path;
    hostsim_wire_exchange(&wire);
    CHECK(test, hostsim_last_wire(&copy, &sent));
    CHECK(test, core_str_eq(sent.path, answer.path));
}

CTEST_SUITE("hostsim_wire",
    {"watch_sent_records_extra_header_pairs_in_order", t_watch_sent_records_extra_header_pairs_in_order},
    {"watch_sent_without_extra_headers_has_none", t_watch_sent_without_extra_headers_has_none},
    {"watch_sent_records_the_final_path", t_watch_sent_records_the_final_path},
    {"watch_sent_flags_a_copy_too_small_for_headers", t_watch_sent_flags_a_copy_too_small_for_headers})
