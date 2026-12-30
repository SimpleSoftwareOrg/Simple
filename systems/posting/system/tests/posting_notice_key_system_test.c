#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/system/tests/posting_notices_kit.h"

enum { NOTICE_KEY_WAIT_S = 60, NOTICE_KEY_DAY_TICKS = 1440, NOTICE_KEY_NO_SECRET = 6, NOTICE_KEY_LOCKED = 12, NOTICE_KEY_STAFF = 2 };

static const char NOTICE_KEY_ON[] = "{\"kind\":\"notices\",\"chat\":\"-1001234567890\",\"enabled\":true}";
static const char NOTICE_KEY_SHOW[] = "{\"kind\":\"notices\"}";
static const char NOTICE_KEY_RETURNS[] = "They come on by themselves once the key is in the key store.";

static uint32_t notice_key_requests(ctest_t *test, uint32_t most, uint32_t ticks) {
    const uint32_t before = e2e_area_count_kind(approval_kit_bench(), CHANNELS_OUTCALL_REQUEST);
    uint32_t count = 0u;
    for (uint32_t tick = 0; tick < ticks && count < most; tick++) {
        CHECK_EQ_I64(test, posting_bench_tick(approval_kit_bench(), NOTICE_KEY_WAIT_S - 2), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels_only(approval_kit_bench(), 1u), EVSTEP_DONE);
        count = e2e_area_count_kind(approval_kit_bench(), CHANNELS_OUTCALL_REQUEST) - before;
    }
    return count;
}

static void notice_key_store(ctest_t *test, uint8_t state, uint8_t held, uint32_t version) {
    channels_store_seen seen = {.at_utc = POSTING_BENCH_START_UTC, .state = state};
    seen.held[NOTICE_KEY_STAFF] = held;
    seen.version[NOTICE_KEY_STAFF] = version;
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), CHANNELS_STORE_SEEN, &seen, sizeof seen), EVSTEP_DONE);
}

static bool notice_key_tool(ctest_t *test, const char *args, const char *words) {
    return approval_kit_tool(test, NOTICES_TOOL_RULE, args) && approval_kit_says(words);
}

static void notice_key_first(ctest_t *test, uint8_t held, uint8_t outcome) {
    const e2e_answer_spec answer = {.outcome = outcome};
    notices_kit_open(test);
    CHECK_EQ_I64(test, e2e_set_route_id(approval_kit_bench(), 1u, EDITORIAL_ROUTE_ID_CHAT, "-1001111111111"), EVSTEP_DONE);
    CHECK(test, notice_key_tool(test, NOTICE_KEY_ON, "Messages about alerts are on."));
    notice_key_store(test, CHANNELS_STORE_OPEN, held, held == CHANNELS_STORE_KEY_THERE ? 3u : 0u);
    CHECK_EQ_U64(test, notice_key_requests(test, 1u, NOTICE_KEY_DAY_TICKS), 1u);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
}

static void notice_key_stops(ctest_t *test) {
    notice_key_first(test, CHANNELS_STORE_KEY_MISSING, NOTICE_KEY_NO_SECRET);
    CHECK(test, notice_key_tool(test, NOTICE_KEY_SHOW, NOTICE_KEY_RETURNS));
}

static void notice_key_stays_off(ctest_t *test, const char *args) {
    notice_key_stops(test);
    CHECK(test, notice_key_tool(test, args, "Messages about alerts are off"));
    CHECK(test, !approval_kit_says("by themselves") && !approval_kit_says("tries again"));
    approval_kit_restart(test);
    notice_key_store(test, CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_THERE, 1u);
    CHECK_EQ_U64(test, notice_key_requests(test, 1u, NOTICE_KEY_DAY_TICKS), 0u);
    CHECK(test, notice_key_tool(test, NOTICE_KEY_SHOW, "Messages about alerts are off"));
}

static void t_an_off_by_hand_after_the_missing_key_stays(ctest_t *test) {
    notice_key_stays_off(test, "{\"kind\":\"notices\",\"enabled\":false}");
}

static void t_an_off_together_with_a_new_time_stays_too(ctest_t *test) {
    notice_key_stays_off(test, "{\"kind\":\"notices\",\"daily\":\"11:00\",\"enabled\":false}");
    CHECK(test, approval_kit_says("Daily message at 11:00."));
}

static void t_an_off_between_the_look_and_the_next_tick_stays(ctest_t *test) {
    notice_key_stops(test);
    notice_key_store(test, CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_THERE, 1u);
    CHECK(test, notice_key_tool(test, "{\"kind\":\"notices\",\"enabled\":false}", "Messages about alerts are off"));
    CHECK_EQ_U64(test, notice_key_requests(test, 1u, NOTICE_KEY_DAY_TICKS), 0u);
    CHECK(test, notice_key_tool(test, NOTICE_KEY_SHOW, "Messages about alerts are off"));
}

static void t_a_new_time_alone_goes_on_waiting(ctest_t *test) {
    notice_key_stops(test);
    CHECK(test, notice_key_tool(test, "{\"kind\":\"notices\",\"daily\":\"11:00\"}", NOTICE_KEY_RETURNS));
    approval_kit_restart(test);
    notice_key_store(test, CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_MISSING, 0u);
    CHECK(test, notice_key_tool(test, NOTICE_KEY_SHOW, NOTICE_KEY_RETURNS));
    notice_key_store(test, CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_THERE, 1u);
    CHECK_EQ_U64(test, notice_key_requests(test, 1u, NOTICE_KEY_DAY_TICKS), 1u);
    CHECK(test, notice_key_tool(test, NOTICE_KEY_SHOW, "Messages about alerts are on."));
    CHECK(test, approval_kit_says("Daily message at 11:00."));
}

static void t_a_locked_store_keeps_the_first_message(ctest_t *test) {
    notice_key_first(test, CHANNELS_STORE_KEY_THERE, NOTICE_KEY_LOCKED);
    notice_key_store(test, CHANNELS_STORE_LOCKED, CHANNELS_STORE_KEY_NOT_KNOWN, 0u);
    CHECK(test, notice_key_tool(test, NOTICE_KEY_SHOW, "Messages about alerts are on."));
    CHECK(test, approval_kit_says("the key store is locked or cannot be reached. Simple tries again later."));
    CHECK_EQ_U64(test, notice_key_requests(test, 1u, 50u), 0u);
    approval_kit_restart(test);
    notice_key_store(test, CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_THERE, 3u);
    CHECK_EQ_U64(test, notice_key_requests(test, 1u, 5u), 1u);
}

static void t_a_key_that_was_there_and_is_entered_again_brings_them_back(ctest_t *test) {
    notice_key_first(test, CHANNELS_STORE_KEY_THERE, NOTICE_KEY_NO_SECRET);
    CHECK(test, notice_key_tool(test, NOTICE_KEY_SHOW, "Repair the reason below, then switch them on again."));
    notice_key_store(test, CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_THERE, 3u);
    CHECK_EQ_U64(test, notice_key_requests(test, 1u, 5u), 0u);
    notice_key_store(test, CHANNELS_STORE_OPEN, CHANNELS_STORE_KEY_THERE, 4u);
    CHECK_EQ_U64(test, notice_key_requests(test, 1u, NOTICE_KEY_DAY_TICKS), 1u);
}

static void notice_key_alert(ctest_t *test, const char *has, const char *lacks) {
    CHECK(test, approval_kit_tool(test, NOTICES_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says(has));
    CHECK(test, !approval_kit_says(lacks));
}

static void t_the_alert_says_what_happens_with_and_without_a_store(ctest_t *test) {
    notice_key_stops(test);
    notice_key_alert(test, "the messages to the staff group wait", "sets enabled=true again");
    notice_key_alert(test, "then the messages go on by themselves", "rule_set");
    approval_kit_restart(test);
    notice_key_alert(test, "sets enabled=true again", "by themselves");
    CHECK(test, notice_key_tool(test, NOTICE_KEY_SHOW, "then switch them on again."));
    CHECK(test, !approval_kit_says("by themselves"));
}

CTEST_SUITE("posting_notice_key_system",
            {"an_off_by_hand_after_the_missing_key_stays", t_an_off_by_hand_after_the_missing_key_stays},
            {"an_off_together_with_a_new_time_stays_too", t_an_off_together_with_a_new_time_stays_too},
            {"an_off_between_the_look_and_the_next_tick_stays", t_an_off_between_the_look_and_the_next_tick_stays},
            {"a_new_time_alone_goes_on_waiting", t_a_new_time_alone_goes_on_waiting},
            {"a_locked_store_keeps_the_first_message", t_a_locked_store_keeps_the_first_message},
            {"a_key_that_was_there_and_is_entered_again_brings_them_back", t_a_key_that_was_there_and_is_entered_again_brings_them_back},
            {"the_alert_says_what_happens_with_and_without_a_store", t_the_alert_says_what_happens_with_and_without_a_store})
