#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/linelink/tests/kit.h"

enum { STEP_MS = 10 };

typedef struct bad_talk {
    const char *text;
    uint32_t came;
    uint32_t reason;
} bad_talk;

static const bad_talk talks[] = {
    {"line 1 1 0\nhello\n", 0, LINE_CLOSED_NOT_UNDERSTOOD},
    {"line 1 1 0\nline 1 1 0\n", 0, LINE_CLOSED_NOT_UNDERSTOOD},
    {"line 1 1 0\nsay 1 16385\n", 0, LINE_CLOSED_TOO_LONG},
    {"line 1 1 0\nsay 2 0\n", 0, LINE_CLOSED_COUNT},
    {"line 1 1 0\nsay 1 0\nsay 3 0\n", 1, LINE_CLOSED_COUNT},
    {"line 1 1 0\ntaken 1\n", 0, LINE_CLOSED_COUNT},
    {"line 1 1 1\n", 0, LINE_CLOSED_COUNT},
};

static uint32_t talk(const char *text) {
    return linelink_raw(text, strlen(text) & UINT32_MAX);
}

static bool begin(void) {
    linelink_kit_reset();
    return linelink_kit_start();
}

static bool is_closed(uint32_t client) {
    return hostsim_unix_settled(&linelink_kit.net, client);
}

static void t_a_fault_of_the_helper_closes_with_its_reason(ctest_t *test) {
    const kit_log *log = linelink_kit_log();
    for (size_t index = 0; index < sizeof talks / sizeof talks[0]; index++) {
        uint32_t client;
        CHECK(test, begin());
        client = talk(talks[index].text);
        CHECK(test, linelink_kit_turns(6, STEP_MS));
        CHECK(test, is_closed(client));
        CHECK_EQ_U64(test, log->opened, 1);
        CHECK_EQ_U64(test, log->closed, 1);
        CHECK_EQ_U64(test, log->closed_reason, talks[index].reason);
        CHECK_EQ_U64(test, log->came[1], talks[index].came);
    }
}

static void t_before_a_greeting_there_is_no_event(ctest_t *test) {
    static const char *const early[] = {"say 1 0\n", "taken 0\n", "GET / HTTP/1.1\n", "line 9 1 0\n"};
    for (size_t index = 0; index < sizeof early / sizeof early[0]; index++) {
        uint32_t client;
        CHECK(test, begin());
        client = talk(early[index]);
        CHECK(test, linelink_kit_turns(4, STEP_MS));
        CHECK(test, is_closed(client));
        CHECK_EQ_U64(test, linelink_kit_log()->opened + linelink_kit_log()->closed, 0);
    }
}

static void t_an_end_and_an_error_are_both_gone(ctest_t *test) {
    uint32_t client;
    CHECK(test, begin());
    client = talk("line 1 1 0\nsay 1 0\nsay 2 0\n");
    CHECK(test, hostsim_unix_client_end(&linelink_kit.net, client, linelink_kit.clock.mono_ms));
    CHECK(test, linelink_kit_turns(6, STEP_MS));
    CHECK_EQ_U64(test, linelink_kit_log()->came[1], 2);
    CHECK_EQ_U64(test, linelink_kit_log()->closed_reason, LINE_CLOSED_GONE);
    client = talk("line 1 1 0\n");
    CHECK(test, linelink_kit_turns(3, STEP_MS));
    CHECK(test, hostsim_unix_client_reset(&linelink_kit.net, client, linelink_kit.clock.mono_ms));
    CHECK(test, linelink_kit_ask(1, 1, 3));
    CHECK(test, linelink_kit_turns(3, STEP_MS));
    CHECK_EQ_U64(test, linelink_kit_log()->closed, 2);
    CHECK_EQ_U64(test, linelink_kit_log()->closed_reason, LINE_CLOSED_GONE);
}

static void t_the_newer_connection_gets_the_place(ctest_t *test) {
    uint32_t older;
    uint32_t newer;
    CHECK(test, begin());
    older = talk("line 1 3 0\n");
    CHECK(test, linelink_kit_turns(3, STEP_MS));
    newer = talk("line 1 3 0\n");
    CHECK(test, linelink_kit_turns(5, STEP_MS));
    CHECK(test, is_closed(older));
    CHECK(test, !is_closed(newer));
    CHECK_EQ_U64(test, linelink_kit_log()->opened, 2);
    CHECK_EQ_U64(test, linelink_kit_log()->closed, 1);
    CHECK_EQ_U64(test, linelink_kit_log()->closed_reason, LINE_CLOSED_REPLACED);
    CHECK_EQ_U64(test, linelink_kit_log()->closed_connection, 3);
}

static bool say_more(uint32_t client, const char *text) {
    const hostsim_unix_span span = {.ptr = text, .len = strlen(text) & UINT32_MAX};
    return hostsim_unix_client_more(&linelink_kit.net, client, linelink_kit.clock.mono_ms, span);
}

static bool end(uint32_t client) {
    return hostsim_unix_client_end(&linelink_kit.net, client, linelink_kit.clock.mono_ms);
}

static bool fill_the_inbox(uint64_t number) {
    for (uint64_t next = number; next < number + 2u; next++) {
        const line_text ask = {.number = next, .connection = 3};
        const evhost_input input = {.system = 0, .kind = KIT_ASK, .len = sizeof ask, .payload = (const unsigned char *)&ask};
        if (evhost_push(&linelink_kit.host, &input) != EVHOST_OK) return false;
    }
    return true;
}

static bool two_wait_behind_a_line(uint32_t *older, uint32_t *newer) {
    uint32_t other;
    uint32_t first;
    if (!begin()) return false;
    other = talk("line 1 2 0\n");
    if (!linelink_kit_turns(2, STEP_MS)) return false;
    first = talk("line 1 1 0\n");
    if (!linelink_kit_turns(3, STEP_MS) || !say_more(first, "say 1 0\n")) return false;
    *older = talk("line 1 1 0\n");
    if (!fill_the_inbox(1) || !linelink_kit_turn() || !end(first) || !end(other)) return false;
    *newer = talk("line 1 1 0\n");
    return fill_the_inbox(3);
}

static void t_of_two_that_wait_for_an_answer_the_newer_wins(ctest_t *test) {
    uint32_t older = 0;
    uint32_t newer = 0;
    CHECK(test, two_wait_behind_a_line(&older, &newer));
    CHECK(test, linelink_kit_turns(20, STEP_MS));
    CHECK_EQ_U64(test, linelink_kit_log()->came[1], 1);
    CHECK(test, is_closed(older));
    CHECK(test, !is_closed(newer));
}

static void t_an_older_connection_that_greets_late_is_cut_off(ctest_t *test) {
    const kit_log *log = linelink_kit_log();
    uint32_t older;
    uint32_t newer;
    CHECK(test, begin());
    older = talk("lin");
    CHECK(test, linelink_kit_turns(2, STEP_MS));
    newer = talk("line 1 1 0\n");
    CHECK(test, linelink_kit_turns(3, STEP_MS));
    CHECK_EQ_U64(test, log->opened, 1);
    CHECK(test, say_more(older, "e 1 1 0\n") && linelink_kit_turns(5, STEP_MS));
    CHECK(test, is_closed(older));
    CHECK(test, !is_closed(newer));
    CHECK_EQ_U64(test, log->opened, 1);
    CHECK_EQ_U64(test, log->closed, 0);
}

static bool four_and(uint32_t clients[LINE_CONNECTIONS], const char *fifth) {
    static const char *const greetings[LINE_CONNECTIONS] = {"line 1 1 0\n", "line 1 2 0\n", "line 1 3 0\n", "line 1 4 0\n"};
    if (!begin()) return false;
    for (uint32_t index = 0; index < LINE_CONNECTIONS; index++) clients[index] = talk(greetings[index]);
    return talk(fifth) != 0 && linelink_kit_turns(20, STEP_MS);
}

static void t_the_newer_connection_wins_with_four_open(ctest_t *test) {
    const kit_log *log = linelink_kit_log();
    uint32_t clients[LINE_CONNECTIONS];
    CHECK(test, four_and(clients, "line 1 1 0\n"));
    CHECK_EQ_U64(test, log->opened, 5);
    CHECK_EQ_U64(test, log->closed, 1);
    CHECK_EQ_U64(test, log->closed_reason, LINE_CLOSED_REPLACED);
    CHECK_EQ_U64(test, log->closed_connection, 1);
    CHECK(test, is_closed(clients[0]));
    CHECK(test, !is_closed(clients[1]) && !is_closed(clients[2]) && !is_closed(clients[3]));
}

static void t_the_one_on_the_fifth_seat_is_replaced_too(ctest_t *test) {
    const kit_log *log = linelink_kit_log();
    uint32_t clients[LINE_CONNECTIONS];
    uint32_t fifth;
    uint32_t newest;
    CHECK(test, four_and(clients, "line 1 1 0\n"));
    fifth = linelink_kit.net.client_count;
    newest = talk("line 1 1 0\n");
    CHECK(test, linelink_kit_turns(20, STEP_MS));
    CHECK_EQ_U64(test, log->opened, 6);
    CHECK_EQ_U64(test, log->closed, 2);
    CHECK_EQ_U64(test, log->closed_reason, LINE_CLOSED_REPLACED);
    CHECK(test, is_closed(fifth));
    CHECK(test, !is_closed(newest));
}

static void t_a_sixth_connection_waits_for_the_one_that_does_not_greet(ctest_t *test) {
    const kit_log *log = linelink_kit_log();
    uint32_t clients[LINE_CONNECTIONS];
    uint32_t sixth;
    CHECK(test, four_and(clients, "lin"));
    sixth = talk("line 1 1 0\n");
    CHECK(test, linelink_kit_turns(20, STEP_MS));
    CHECK(test, !hostsim_unix_client_of(&linelink_kit.net, sixth)->accepted);
    CHECK_EQ_U64(test, log->opened, 4);
    CHECK(test, linelink_kit_turns(LINELINK_STALL_MS / STEP_MS, STEP_MS));
    CHECK_EQ_U64(test, log->opened, 5);
    CHECK_EQ_U64(test, log->closed_reason, LINE_CLOSED_REPLACED);
    CHECK(test, !is_closed(sixth));
}

static void t_a_turn_without_a_host_does_nothing(ctest_t *test) {
    uint32_t client;
    CHECK(test, begin());
    client = talk("line 1 1 0\n");
    evhost_close(&linelink_kit.host);
    linelink_kit_link_only();
    CHECK(test, !hostsim_unix_client_of(&linelink_kit.net, client)->accepted);
}

static void t_a_system_without_the_book_gets_no_helper(ctest_t *test) {
    linelink_config config = linelink_kit_config();
    uint32_t client;
    config.kinds.system = 1;
    CHECK(test, begin());
    hostsim_unix_crash(&linelink_kit.net);
    CHECK(test, linelink_init(&linelink_kit.link, &config));
    client = talk("line 1 1 0\n");
    CHECK(test, linelink_kit_turns(3, STEP_MS));
    CHECK(test, !hostsim_unix_client_of(&linelink_kit.net, client)->accepted);
}

static void t_the_states_hold_at_every_step(ctest_t *test) {
    CHECK(test, begin());
    linelink_kit.host.config.check_states = true;
    (void)talk("line 1 1 0\nsay 1 2\nab");
    CHECK(test, linelink_kit_ask(1, 1, 3) && linelink_kit_ask(1, 3, 3));
    CHECK(test, linelink_kit_turns(6, STEP_MS));
    CHECK_EQ_U64(test, linelink_kit_log()->came[1], 1);
    CHECK_EQ_U64(test, linelink_kit_log()->refusals, 1);
}

CTEST_SUITE("linelink_close",
            {"a_fault_of_the_helper_closes_with_its_reason", t_a_fault_of_the_helper_closes_with_its_reason},
            {"before_a_greeting_there_is_no_event", t_before_a_greeting_there_is_no_event},
            {"an_end_and_an_error_are_both_gone", t_an_end_and_an_error_are_both_gone},
            {"the_newer_connection_gets_the_place", t_the_newer_connection_gets_the_place},
            {"of_two_that_wait_for_an_answer_the_newer_wins", t_of_two_that_wait_for_an_answer_the_newer_wins},
            {"an_older_connection_that_greets_late_is_cut_off", t_an_older_connection_that_greets_late_is_cut_off},
            {"the_newer_connection_wins_with_four_open", t_the_newer_connection_wins_with_four_open},
            {"the_one_on_the_fifth_seat_is_replaced_too", t_the_one_on_the_fifth_seat_is_replaced_too},
            {"a_sixth_connection_waits_for_the_one_that_does_not_greet",
             t_a_sixth_connection_waits_for_the_one_that_does_not_greet},
            {"a_turn_without_a_host_does_nothing", t_a_turn_without_a_host_does_nothing},
            {"a_system_without_the_book_gets_no_helper", t_a_system_without_the_book_gets_no_helper},
            {"the_states_hold_at_every_step", t_the_states_hold_at_every_step})
