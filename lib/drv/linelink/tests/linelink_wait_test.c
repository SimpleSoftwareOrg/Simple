#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/linelink/tests/kit.h"

enum { STEP_MS = 10, LARGE = 5000, SMALL = 3 };

static kit_helper deaf;
static kit_helper busy;

static bool begin(void) {
    linelink_kit_reset();
    memset(&deaf, 0, sizeof deaf);
    memset(&busy, 0, sizeof busy);
    deaf.connection = 1;
    busy.connection = 2;
    busy.length = SMALL;
    return linelink_kit_start();
}

static bool rounds(kit_helper *helper, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        linelink_helper_step(helper);
        if (!linelink_kit_turns(2, STEP_MS)) return false;
    }
    return true;
}

static bool fill(uint64_t first, uint64_t last, uint32_t length) {
    for (uint64_t number = first; number <= last; number++) {
        if (!linelink_kit_ask(1, number, length)) return false;
    }
    return true;
}

static bool stuck(void) {
    if (!begin() || !fill(1, 3, LARGE)) return false;
    deaf.deaf = true;
    linelink_helper_step(&deaf);
    return linelink_kit_turns(2, 0) && linelink_kit_log()->opened == 1;
}

static void t_a_helper_that_does_not_read_does_not_stop_the_loop(ctest_t *test) {
    const kit_log *log = linelink_kit_log();
    CHECK(test, stuck());
    busy.made = 5;
    CHECK(test, linelink_kit_ask(2, 1, SMALL));
    CHECK(test, rounds(&busy, 20));
    CHECK_EQ_U64(test, log->came[2], 5);
    CHECK_EQ_U64(test, busy.got, 1);
    CHECK_EQ_U64(test, linelink_kit.clock.mono_ms, KIT_START_MS + 20 * 2 * STEP_MS);
    CHECK(test, linelink_kit_turns(959, STEP_MS));
    CHECK_EQ_U64(test, log->closed, 0);
    CHECK(test, linelink_kit_turns(2, STEP_MS));
    CHECK_EQ_U64(test, log->closed_reason, LINE_CLOSED_STALLED);
    CHECK_EQ_U64(test, log->closed_connection, 1);
    deaf.deaf = false;
    CHECK(test, rounds(&deaf, 30));
    CHECK_EQ_U64(test, deaf.got, 3);
    CHECK_EQ_U64(test, log->taken[1], 3);
    CHECK_EQ_U64(test, deaf.faults + busy.faults + log->broken + log->garbled, 0);
}

static void t_a_pause_of_main_is_not_blamed_on_the_helper(ctest_t *test) {
    const drv port = linelink_driver(&linelink_kit.link);
    const drv_turn low = {.accept = true, .low_space = true};
    CHECK(test, stuck());
    simclock_advance(&linelink_kit.clock, 2 * LINELINK_STALL_MS);
    CHECK(test, linelink_kit_turns(2, STEP_MS));
    CHECK_EQ_U64(test, linelink_kit_log()->closed, 0);
    for (uint32_t index = 0; index < 3; index++) {
        simclock_advance(&linelink_kit.clock, LINELINK_STALL_MS);
        port.ops->turn(port.self, &low);
    }
    linelink_kit_link_only();
    CHECK(test, linelink_kit_host_only());
    CHECK_EQ_U64(test, linelink_kit_log()->closed, 0);
}

static void t_while_the_disk_is_low_nothing_is_read(ctest_t *test) {
    const drv port = linelink_driver(&linelink_kit.link);
    const drv_turn low = {.accept = true, .low_space = true};
    CHECK(test, begin());
    CHECK(test, linelink_kit_turn());
    (void)linelink_raw("line 1 1 0\n", 11);
    for (uint32_t index = 0; index < 3; index++) port.ops->turn(port.self, &low);
    CHECK(test, linelink_kit_host_only());
    CHECK_EQ_U64(test, linelink_kit_log()->opened, 0);
    CHECK(test, linelink_kit_turns(2, STEP_MS));
    CHECK_EQ_U64(test, linelink_kit_log()->opened, 1);
}

static void t_256_lines_wait_and_no_more(ctest_t *test) {
    const kit_log *log = linelink_kit_log();
    CHECK(test, begin());
    CHECK(test, fill(1, LINE_WAITING_MOST, SMALL));
    CHECK(test, linelink_kit_turns(2, STEP_MS));
    CHECK(test, fill(LINE_WAITING_MOST + 1, LINE_WAITING_MOST + 2, SMALL));
    CHECK(test, linelink_kit_turns(3, STEP_MS));
    CHECK_EQ_U64(test, log->refusals, 0);
    CHECK(test, rounds(&deaf, 30));
    CHECK_EQ_U64(test, deaf.got, LINE_WAITING_MOST);
    CHECK_EQ_U64(test, log->taken[1], LINE_WAITING_MOST);
    CHECK_EQ_U64(test, log->refusals, 1);
    CHECK_EQ_U64(test, log->refused_reason, LINE_REFUSED_FULL);
    CHECK_EQ_U64(test, log->refused_number, LINE_WAITING_MOST + 1);
    CHECK(test, fill(LINE_WAITING_MOST + 1, LINE_WAITING_MOST + 1, SMALL));
    CHECK(test, rounds(&deaf, 5));
    CHECK_EQ_U64(test, deaf.got, LINE_WAITING_MOST + 1);
    CHECK_EQ_U64(test, log->refusals, 1);
    CHECK_EQ_U64(test, deaf.faults + log->broken + log->garbled, 0);
}

static bool answer_ends(uint32_t client, const char *text) {
    const hostsim_unix_client *seen = hostsim_unix_client_of(&linelink_kit.net, client);
    size_t len = strlen(text);
    return seen != NULL && seen->answer_len >= len && memcmp(seen->answer + seen->answer_len - len, text, len) == 0;
}

static void t_a_full_window_is_told_when_there_is_room(ctest_t *test) {
    static const char head[] = "line 1 1 0\n";
    const kit_log *log = linelink_kit_log();
    const hostsim_unix_span one = {.ptr = "taken 1\n", .len = 8};
    uint32_t client;
    CHECK(test, begin() && fill(1, LINE_WAITING_MOST + 1, 0));
    client = linelink_raw(head, sizeof head - 1u);
    CHECK(test, linelink_kit_turns(30, STEP_MS));
    CHECK_EQ_U64(test, log->refusals, 0);
    CHECK(test, hostsim_unix_client_more(&linelink_kit.net, client, linelink_kit.clock.mono_ms, one));
    CHECK(test, linelink_kit_turns(4, STEP_MS));
    CHECK_EQ_U64(test, log->taken[1], 1);
    CHECK_EQ_U64(test, log->refusals, 1);
    CHECK_EQ_U64(test, log->refused_number, LINE_WAITING_MOST + 1);
    CHECK(test, fill(LINE_WAITING_MOST + 1, LINE_WAITING_MOST + 2, 0));
    CHECK(test, linelink_kit_turns(4, STEP_MS));
    CHECK_EQ_U64(test, log->refusals, 1);
}

static void t_a_line_refused_after_the_last_taken_is_told_with_room(ctest_t *test) {
    static const char head[] = "line 1 1 0\n";
    const kit_log *log = linelink_kit_log();
    const hostsim_unix_span all = {.ptr = "taken 256\n", .len = 10};
    const line_text ask = {.number = LINE_WAITING_MOST + 1, .connection = 1};
    const evhost_input input = {.system = 0, .kind = KIT_ASK, .len = sizeof ask, .payload = (const unsigned char *)&ask};
    uint32_t client;
    CHECK(test, begin() && fill(1, LINE_WAITING_MOST, 0));
    client = linelink_raw(head, sizeof head - 1u);
    CHECK(test, linelink_kit_turns(30, STEP_MS));
    CHECK(test, hostsim_unix_client_more(&linelink_kit.net, client, linelink_kit.clock.mono_ms, all));
    CHECK(test, evhost_push(&linelink_kit.host, &input) == EVHOST_OK);
    CHECK(test, linelink_kit_turns(4, STEP_MS));
    CHECK_EQ_U64(test, log->taken[1], LINE_WAITING_MOST);
    CHECK_EQ_U64(test, log->refusals, 1);
    CHECK_EQ_U64(test, log->refused_number, LINE_WAITING_MOST + 1);
    CHECK(test, fill(LINE_WAITING_MOST + 1, LINE_WAITING_MOST + 1, 0));
    CHECK(test, linelink_kit_turns(4, STEP_MS));
    CHECK_EQ_U64(test, log->refusals, 1);
    CHECK(test, answer_ends(client, "say 257 0\n"));
}

static bool answer_begins(uint32_t client, const char *text) {
    const hostsim_unix_client *seen = hostsim_unix_client_of(&linelink_kit.net, client);
    size_t len = strlen(text);
    return seen != NULL && seen->answer_len >= len && memcmp(seen->answer, text, len) == 0;
}

static bool taken_300(void) {
    if (!begin() || !fill(1, LINE_WAITING_MOST, 0) || !rounds(&deaf, 30)) return false;
    if (!fill(LINE_WAITING_MOST + 1, 300, 0) || !rounds(&deaf, 30)) return false;
    linelink_helper_cut(&deaf);
    return linelink_kit_turns(3, STEP_MS) && linelink_kit_log()->taken[1] == 300;
}

static uint32_t greet_with_0_and_add_a_line(void) {
    static const char head[] = "line 1 1 0\n";
    uint32_t client;
    if (!taken_300()) return 0;
    client = linelink_raw(head, sizeof head - 1u);
    if (!linelink_kit_turns(3, STEP_MS) || !fill(301, 301, 0) || !linelink_kit_turns(30, STEP_MS)) return 0;
    return client;
}

static void t_who_greets_with_0_gets_the_last_256_and_none_is_written_over(ctest_t *test) {
    const kit_log *log = linelink_kit_log();
    const hostsim_unix_span one = {.ptr = "taken 45\n", .len = 9};
    uint32_t client = greet_with_0_and_add_a_line();
    CHECK(test, client != 0);
    CHECK(test, answer_begins(client, "line 1 1 0\nsay 45 0\nsay 46 0\n"));
    CHECK(test, answer_ends(client, "say 300 0\n"));
    CHECK_EQ_U64(test, log->refusals, 0);
    CHECK(test, hostsim_unix_client_more(&linelink_kit.net, client, linelink_kit.clock.mono_ms, one));
    CHECK(test, linelink_kit_turns(4, STEP_MS));
    CHECK_EQ_U64(test, log->taken[1], 45);
    CHECK_EQ_U64(test, log->refusals, 1);
    CHECK_EQ_U64(test, log->refused_number, 301);
    CHECK(test, fill(301, 301, 0));
    CHECK(test, linelink_kit_turns(4, STEP_MS));
    CHECK(test, answer_ends(client, "say 300 0\nsay 301 0\n"));
}

static void t_a_refusal_is_told_after_a_crash_too(ctest_t *test) {
    const kit_log *log = linelink_kit_log();
    CHECK(test, begin());
    CHECK(test, fill(1, LINE_WAITING_MOST + 1, SMALL));
    linelink_kit_crash();
    CHECK(test, linelink_kit_start());
    CHECK(test, rounds(&deaf, 30));
    CHECK_EQ_U64(test, deaf.got, LINE_WAITING_MOST);
    CHECK_EQ_U64(test, log->refusals, 1);
    CHECK_EQ_U64(test, log->refused_number, LINE_WAITING_MOST + 1);
    linelink_kit_crash();
    CHECK(test, linelink_kit_start());
    CHECK(test, linelink_kit_turns(3, STEP_MS));
    CHECK_EQ_U64(test, log->refusals, 1);
    CHECK_EQ_U64(test, deaf.faults, 0);
}

static void t_a_number_that_is_not_next_is_refused(ctest_t *test) {
    const kit_log *log = linelink_kit_log();
    CHECK(test, begin());
    CHECK(test, fill(1, 1, SMALL) && fill(3, 3, SMALL));
    linelink_kit_link_only();
    linelink_kit_link_only();
    CHECK(test, linelink_kit_turns(3, STEP_MS));
    CHECK_EQ_U64(test, log->refused_reason, LINE_REFUSED_NUMBER);
    CHECK_EQ_U64(test, log->refused_number, 2);
    CHECK_EQ_U64(test, log->refusals, 1);
    CHECK(test, fill(1, 1, SMALL));
    CHECK(test, linelink_kit_turns(3, STEP_MS));
    CHECK_EQ_U64(test, log->refusals, 2);
    CHECK(test, fill(2, 3, SMALL));
    CHECK(test, rounds(&deaf, 6));
    CHECK_EQ_U64(test, deaf.got, 3);
    CHECK_EQ_U64(test, deaf.faults, 0);
}

static void t_a_wrong_number_is_told_at_once_with_a_full_window(ctest_t *test) {
    const kit_log *log = linelink_kit_log();
    CHECK(test, begin());
    CHECK(test, fill(1, LINE_WAITING_MOST, 0) && fill(LINE_WAITING_MOST + 2, LINE_WAITING_MOST + 2, 0));
    CHECK(test, linelink_kit_turns(3, STEP_MS));
    CHECK_EQ_U64(test, log->refusals, 1);
    CHECK_EQ_U64(test, log->refused_reason, LINE_REFUSED_NUMBER);
    CHECK_EQ_U64(test, log->refused_number, LINE_WAITING_MOST + 1);
}

static void t_who_never_greets_is_cut_off_after_10_s(ctest_t *test) {
    uint32_t client;
    CHECK(test, begin());
    client = linelink_raw("lin", 3);
    CHECK(test, linelink_kit_turn());
    CHECK(test, linelink_kit_turns(1000, STEP_MS));
    CHECK(test, !hostsim_unix_settled(&linelink_kit.net, client));
    CHECK(test, linelink_kit_turn());
    CHECK(test, hostsim_unix_settled(&linelink_kit.net, client));
    CHECK_EQ_U64(test, linelink_kit_log()->opened + linelink_kit_log()->closed, 0);
}

static void t_a_quiet_helper_stays_connected(ctest_t *test) {
    CHECK(test, begin());
    CHECK(test, rounds(&busy, 5));
    CHECK(test, linelink_kit_turns(2000, STEP_MS));
    CHECK_EQ_U64(test, linelink_kit_log()->opened, 1);
    CHECK_EQ_U64(test, linelink_kit_log()->closed, 0);
}

CTEST_SUITE("linelink_wait",
            {"a_helper_that_does_not_read_does_not_stop_the_loop", t_a_helper_that_does_not_read_does_not_stop_the_loop},
            {"a_pause_of_main_is_not_blamed_on_the_helper", t_a_pause_of_main_is_not_blamed_on_the_helper},
            {"while_the_disk_is_low_nothing_is_read", t_while_the_disk_is_low_nothing_is_read},
            {"256_lines_wait_and_no_more", t_256_lines_wait_and_no_more},
            {"a_full_window_is_told_when_there_is_room", t_a_full_window_is_told_when_there_is_room},
            {"a_line_refused_after_the_last_taken_is_told_with_room", t_a_line_refused_after_the_last_taken_is_told_with_room},
            {"who_greets_with_0_gets_the_last_256_and_none_is_written_over",
             t_who_greets_with_0_gets_the_last_256_and_none_is_written_over},
            {"a_refusal_is_told_after_a_crash_too", t_a_refusal_is_told_after_a_crash_too},
            {"a_number_that_is_not_next_is_refused", t_a_number_that_is_not_next_is_refused},
            {"a_wrong_number_is_told_at_once_with_a_full_window", t_a_wrong_number_is_told_at_once_with_a_full_window},
            {"who_never_greets_is_cut_off_after_10_s", t_who_never_greets_is_cut_off_after_10_s},
            {"a_quiet_helper_stays_connected", t_a_quiet_helper_stays_connected})
