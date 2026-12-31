#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/linelink/tests/kit.h"

enum { ROUNDS = 40, STEP_MS = 10 };

static kit_helper helpers[LINE_CONNECTIONS];
static unsigned char raw_bytes[64 + LINE_TEXT_MOST + 1];

static bool begin(uint32_t length) {
    linelink_kit_reset();
    memset(helpers, 0, sizeof helpers);
    for (uint32_t index = 0; index < LINE_CONNECTIONS; index++) {
        helpers[index].connection = index + 1u;
        helpers[index].length = length;
    }
    return linelink_kit_start();
}

static bool rounds(uint32_t count, uint32_t speakers) {
    for (uint32_t index = 0; index < count; index++) {
        for (uint32_t speaker = 0; speaker < speakers; speaker++) linelink_helper_step(&helpers[speaker]);
        if (!linelink_kit_turns(2, STEP_MS)) return false;
    }
    return true;
}

static bool answer_has(uint32_t client, const char *text) {
    const hostsim_unix_client *seen = hostsim_unix_client_of(&linelink_kit.net, client);
    size_t len = strlen(text);
    if (seen == NULL) return false;
    for (size_t index = 0; index + len <= seen->answer_len; index++) {
        if (memcmp(seen->answer + index, text, len) == 0) return true;
    }
    return false;
}

static void t_a_line_of_16_kib_and_one_byte_more(ctest_t *test) {
    static const char head[] = "line 1 1 1\nsay 2 16385\n";
    const kit_log *log = linelink_kit_log();
    CHECK(test, begin(LINE_TEXT_MOST));
    helpers[0].made = 1;
    CHECK(test, linelink_kit_ask(1, 1, LINE_TEXT_MOST));
    CHECK(test, rounds(ROUNDS, 1));
    CHECK_EQ_U64(test, log->came[1], 1);
    CHECK_EQ_U64(test, log->last_length, LINE_TEXT_MOST);
    CHECK_EQ_U64(test, helpers[0].got, 1);
    CHECK_EQ_U64(test, helpers[0].faults + log->broken + log->garbled, 0);
    linelink_helper_cut(&helpers[0]);
    CHECK(test, linelink_kit_turns(2, STEP_MS));
    memset(raw_bytes, 'x', sizeof raw_bytes);
    memcpy(raw_bytes, head, sizeof head - 1u);
    CHECK(test, linelink_raw(raw_bytes, sizeof head - 1u + LINE_TEXT_MOST + 1u) != 0);
    CHECK(test, linelink_kit_turns(4, STEP_MS));
    CHECK_EQ_U64(test, log->came[1], 1);
    CHECK_EQ_U64(test, log->closed, 2);
    CHECK_EQ_U64(test, log->closed_reason, LINE_CLOSED_TOO_LONG);
}

static void t_taken_comes_after_the_line_is_stored(ctest_t *test) {
    uint32_t client;
    CHECK(test, begin(0));
    client = linelink_raw("line 1 1 0\nsay 1 0\n", 19);
    for (uint32_t index = 0; index < 4; index++) linelink_kit_link_only();
    CHECK_EQ_U64(test, linelink_kit_log()->came[1], 0);
    CHECK(test, answer_has(client, "line 1 1 0\n"));
    CHECK(test, !answer_has(client, "taken"));
    CHECK(test, linelink_kit_host_only());
    CHECK_EQ_U64(test, linelink_kit_log()->came[1], 1);
    CHECK_EQ_U64(test, linelink_driver(&linelink_kit.link).ops->idle_ms(&linelink_kit.link), 0);
    linelink_kit_link_only();
    CHECK(test, answer_has(client, "taken 1\n"));
    CHECK_EQ_U64(test, linelink_driver(&linelink_kit.link).ops->idle_ms(&linelink_kit.link), LINELINK_POLL_MS);
}

static void t_a_line_said_twice_is_stored_once_and_taken_twice(ctest_t *test) {
    const hostsim_unix_span again = {.ptr = "say 1 0\n", .len = 8};
    uint32_t client;
    CHECK(test, begin(0));
    client = linelink_raw("line 1 1 0\nsay 1 0\n", 19);
    CHECK(test, linelink_kit_turns(4, STEP_MS));
    CHECK(test, answer_has(client, "line 1 1 0\ntaken 1\n"));
    CHECK(test, hostsim_unix_client_more(&linelink_kit.net, client, linelink_kit.clock.mono_ms, again));
    CHECK(test, linelink_kit_turns(4, STEP_MS));
    CHECK(test, answer_has(client, "line 1 1 0\ntaken 1\ntaken 1\n"));
    CHECK_EQ_U64(test, linelink_kit_log()->came[1], 1);
    CHECK_EQ_U64(test, linelink_kit_log()->broken + linelink_kit_log()->closed, 0);
}

static void t_four_helpers_do_not_mix(ctest_t *test) {
    const kit_log *log = linelink_kit_log();
    CHECK(test, begin(10));
    for (uint32_t index = 0; index < LINE_CONNECTIONS; index++) {
        helpers[index].made = index + 1u;
        for (uint64_t number = 1; number <= 4u - index; number++) CHECK(test, linelink_kit_ask(index + 1u, number, 9));
    }
    CHECK(test, rounds(ROUNDS, LINE_CONNECTIONS));
    for (uint32_t index = 0; index < LINE_CONNECTIONS; index++) {
        CHECK_EQ_U64(test, log->came[index + 1u], index + 1u);
        CHECK_EQ_U64(test, log->taken[index + 1u], 4u - index);
        CHECK_EQ_U64(test, helpers[index].got, 4u - index);
        CHECK_EQ_U64(test, helpers[index].faults, 0);
    }
    CHECK_EQ_U64(test, log->broken + log->garbled + log->refusals, 0);
    CHECK_EQ_U64(test, log->opened, LINE_CONNECTIONS);
}

static void t_a_full_inbox_holds_a_line_and_loses_none(ctest_t *test) {
    const kit_log *log = linelink_kit_log();
    uint32_t held = 0;
    CHECK(test, begin(LINE_TEXT_MOST));
    for (uint32_t index = 0; index < LINE_CONNECTIONS; index++) helpers[index].made = 1;
    for (uint32_t round = 0; round < ROUNDS; round++) {
        for (uint32_t index = 0; index < LINE_CONNECTIONS; index++) linelink_helper_step(&helpers[index]);
        for (uint32_t index = 0; index < 5; index++) linelink_kit_link_only();
        if (drv_inlet_holding(&linelink_kit.link.inlet)) held++;
        CHECK(test, linelink_kit_host_only());
        simclock_advance(&linelink_kit.clock, STEP_MS);
    }
    CHECK(test, held > 0);
    for (uint32_t index = 0; index < LINE_CONNECTIONS; index++) {
        CHECK_EQ_U64(test, log->came[index + 1u], 1);
        CHECK_EQ_U64(test, helpers[index].dropped, 1);
        CHECK_EQ_U64(test, helpers[index].faults, 0);
    }
    CHECK_EQ_U64(test, log->broken + log->garbled + log->closed, 0);
}

static bool more(uint32_t client, const char *text) {
    const hostsim_unix_span span = {.ptr = text, .len = strlen(text) & UINT32_MAX};
    return hostsim_unix_client_more(&linelink_kit.net, client, linelink_kit.clock.mono_ms, span);
}

static uint32_t greet_behind_a_line(void) {
    uint32_t first;
    uint32_t second;
    if (!begin(0)) return 0;
    first = linelink_raw("line 1 1 0\n", 11);
    if (!linelink_kit_turns(3, STEP_MS) || !more(first, "say 1 0\n")) return 0;
    linelink_kit_link_only();
    if (!hostsim_unix_client_end(&linelink_kit.net, first, linelink_kit.clock.mono_ms)) return 0;
    second = linelink_raw("line 1 1 0\n", 11);
    for (uint32_t index = 0; index < 5; index++) linelink_kit_link_only();
    return second;
}

static void t_a_greeting_waits_for_a_line_on_its_way(ctest_t *test) {
    const kit_log *log = linelink_kit_log();
    uint32_t second = greet_behind_a_line();
    CHECK(test, second != 0);
    CHECK_EQ_U64(test, log->came[1], 0);
    CHECK(test, !answer_has(second, "line"));
    CHECK(test, linelink_kit_turns(4, STEP_MS));
    CHECK_EQ_U64(test, log->came[1], 1);
    CHECK(test, answer_has(second, "line 1 1 1\n"));
    CHECK(test, more(second, "say 2 0\n") && linelink_kit_turns(4, STEP_MS));
    CHECK_EQ_U64(test, log->came[1], 2);
    CHECK_EQ_U64(test, log->broken, 0);
}

static uint32_t greet_again_after_taken(ctest_t *test) {
    uint32_t first;
    CHECK(test, begin(0) && linelink_kit_ask(1, 1, 0) && linelink_kit_ask(1, 2, 0));
    first = linelink_raw("line 1 1 0\n", 11);
    CHECK(test, linelink_kit_turns(4, STEP_MS) && more(first, "taken 2\n") && linelink_kit_turns(3, STEP_MS));
    CHECK_EQ_U64(test, linelink_kit_log()->taken[1], 2);
    CHECK(test, hostsim_unix_client_end(&linelink_kit.net, first, linelink_kit.clock.mono_ms));
    CHECK(test, linelink_kit_turns(3, STEP_MS));
    return linelink_raw("line 1 1 1\n", 11);
}

static void t_what_is_above_heard_is_sent_again_once_the_greeting_is_stored(ctest_t *test) {
    const kit_log *log = linelink_kit_log();
    uint32_t second = greet_again_after_taken(test);
    for (uint32_t index = 0; index < 4; index++) linelink_kit_link_only();
    CHECK(test, answer_has(second, "line 1 1 0\n"));
    CHECK(test, !answer_has(second, "say"));
    CHECK(test, linelink_kit_host_only());
    CHECK_EQ_U64(test, log->heard[1], 1);
    CHECK_EQ_U64(test, log->taken[1], 1);
    linelink_kit_link_only();
    CHECK(test, answer_has(second, "line 1 1 0\nsay 2 0\n"));
    CHECK(test, more(second, "taken 2\n") && linelink_kit_turns(4, STEP_MS));
    CHECK_EQ_U64(test, log->taken[1], 2);
    CHECK_EQ_U64(test, log->broken, 0);
}

static void t_a_greeting_waits_for_an_earlier_one_on_its_way(ctest_t *test) {
    uint32_t first;
    uint32_t second;
    CHECK(test, begin(0));
    first = linelink_raw("line 1 1 0\n", 11);
    for (uint32_t index = 0; index < 3; index++) linelink_kit_link_only();
    CHECK(test, answer_has(first, "line 1 1 0\n"));
    CHECK(test, hostsim_unix_client_end(&linelink_kit.net, first, linelink_kit.clock.mono_ms));
    second = linelink_raw("line 1 1 0\n", 11);
    for (uint32_t index = 0; index < 5; index++) linelink_kit_link_only();
    CHECK(test, !answer_has(second, "line"));
    CHECK(test, linelink_kit_turns(3, STEP_MS));
    CHECK(test, answer_has(second, "line 1 1 0\n"));
    CHECK_EQ_U64(test, linelink_kit_log()->opened, 2);
}

static uint32_t say_with_refused(uint16_t kind) {
    uint32_t client;
    linelink_kit_refuse_kind = kind;
    client = linelink_raw("line 1 1 0\nsay 1 0\n", 19);
    (void)linelink_kit_turns(6, STEP_MS);
    linelink_kit_refuse_kind = 0;
    return client;
}

static void t_a_refused_opened_stops_no_line(ctest_t *test) {
    uint32_t client;
    CHECK(test, begin(0) && linelink_kit_ask(1, 1, 0));
    client = say_with_refused(KIT_OPENED);
    CHECK_EQ_U64(test, linelink_kit.host.refusals, 1);
    CHECK_EQ_U64(test, linelink_kit_log()->opened, 1);
    CHECK(test, answer_has(client, "say 1 0\n"));
    CHECK(test, answer_has(client, "taken 1\n"));
}

static void t_a_refused_line_is_stored_and_taken_all_the_same(ctest_t *test) {
    uint32_t client;
    CHECK(test, begin(0));
    client = say_with_refused(KIT_IN);
    CHECK_EQ_U64(test, linelink_kit.host.refusals, 1);
    CHECK_EQ_U64(test, linelink_kit_log()->came[1], 1);
    CHECK(test, answer_has(client, "taken 1\n"));
}

CTEST_SUITE("linelink_lines",
            {"a_line_of_16_kib_and_one_byte_more", t_a_line_of_16_kib_and_one_byte_more},
            {"taken_comes_after_the_line_is_stored", t_taken_comes_after_the_line_is_stored},
            {"a_line_said_twice_is_stored_once_and_taken_twice", t_a_line_said_twice_is_stored_once_and_taken_twice},
            {"four_helpers_do_not_mix", t_four_helpers_do_not_mix},
            {"a_full_inbox_holds_a_line_and_loses_none", t_a_full_inbox_holds_a_line_and_loses_none},
            {"a_greeting_waits_for_a_line_on_its_way", t_a_greeting_waits_for_a_line_on_its_way},
            {"what_is_above_heard_is_sent_again_once_the_greeting_is_stored",
             t_what_is_above_heard_is_sent_again_once_the_greeting_is_stored},
            {"a_greeting_waits_for_an_earlier_one_on_its_way", t_a_greeting_waits_for_an_earlier_one_on_its_way},
            {"a_refused_opened_stops_no_line", t_a_refused_opened_stops_no_line},
            {"a_refused_line_is_stored_and_taken_all_the_same", t_a_refused_line_is_stored_and_taken_all_the_same})
