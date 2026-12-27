#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum { HELD_LATE_BOT = 1, HELD_LATE_CAN_BOTH = 3, HELD_LATE_LIMIT_S = 120, HELD_LATE_TURNS = 5 };

static const char HELD_LATE_POST[] = "10000000000000000000000000000029";
static const char HELD_LATE_OFF[] = "alert kind=posts_held channel=1 severity=info count=1 reason=1 approved post is too late to go out by now, because"
                                    " the channel is switched off action=waiting do=look at waiting and withdraw what is no longer wanted;"
                                    " 1 can still go out: ";
static const char HELD_LATE_DISABLED[] = "alert kind=posts_held channel=1 severity=info count=1 reason=1 approved post is too late to go out by now,"
                                         " because the channel is disabled action=waiting ";

static void held_late_pass(ctest_t *test) {
    for (uint32_t turn = 0; turn < HELD_LATE_TURNS; turn++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 2u), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), CHANNELS_CLOCK_TICK, 1u), EVSTEP_DONE);
        e2e_drain_editorial(approval_kit_bench(), 1u);
    }
}

static void held_late_wait(ctest_t *test, uint32_t seconds) {
    simclock_advance(&approval_kit_bench()->clock, seconds * 1000u);
    held_late_pass(test);
}

static bool held_late_alerts(ctest_t *test, const char *words) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says(words);
}

static void held_late_open(ctest_t *test) {
    const editorial_missed_limit_set limit = {.limit_s = HELD_LATE_LIMIT_S};
    approval_kit_open(test, HELD_LATE_BOT, HELD_LATE_CAN_BOTH);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_MISSED_LIMIT_SET, &limit, sizeof limit), EVSTEP_DONE);
}

static void held_late_enable(ctest_t *test, uint8_t is_enabled) {
    static const char NAME[4] = "chan";
    const editorial_channel_set event = {.channel = HELD_LATE_BOT, .mode = EDITORIAL_MODE_API, .enabled = is_enabled, .lang_count = 1u,
                                         .name_bytes = sizeof NAME};
    unsigned char payload[sizeof event + sizeof NAME];
    memcpy(payload, &event, sizeof event);
    memcpy(payload + sizeof event, NAME, sizeof NAME);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_SET, payload, sizeof payload), EVSTEP_DONE);
}

static void held_late_reach(ctest_t *test, bool is_disabled) {
    const char *words = is_disabled ? HELD_LATE_DISABLED : HELD_LATE_OFF;
    const char *waits = is_disabled
                            ? "alert kind=posts_held channel=1 severity=info count=1 reason=1 approved post waits since its"
                              " planned time and can still go out by itself, because the channel is disabled"
                              " action=channel_set "
                            : "alert kind=posts_held channel=1 severity=info count=1 reason=1 approved post waits since its"
                              " planned time and can still go out by itself, because the channel is switched off"
                              " action=switch_set ";
    held_late_open(test);
    approval_kit_schedule(test, HELD_LATE_BOT, POSTING_BENCH_START_UTC + 90);
    if (is_disabled) held_late_enable(test, 0u);
    else CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), HELD_LATE_BOT, 0u), EVSTEP_DONE);
    held_late_wait(test, 1u);
    CHECK(test, held_late_alerts(test, waits));
    held_late_wait(test, HELD_LATE_LIMIT_S + 100u);
    CHECK(test, held_late_alerts(test, words));
    approval_kit_restart(test);
    CHECK(test, held_late_alerts(test, words));
    CHECK_EQ_U64(test, approval_kit_calls(), 0u);
}

static void t_held_late_is_told_until_it_is_withdrawn(ctest_t *test) {
    for (uint32_t round = 0; round < 2u; round++) {
        held_late_reach(test, round != 0);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(" action=withdraw post_id="));
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
        held_late_pass(test);
        CHECK(test, held_late_alerts(test, "alerts: 0"));
        CHECK_EQ_U64(test, approval_kit_calls(), 0u);
    }
}

static void t_held_late_is_told_until_it_is_planned_again(ctest_t *test) {
    for (uint32_t round = 0; round < 2u; round++) {
        held_late_reach(test, round != 0);
        if (round != 0) held_late_enable(test, 1u);
        else CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), HELD_LATE_BOT, 1u), EVSTEP_DONE);
        held_late_pass(test);
        CHECK(test, !held_late_alerts(test, "posts_held") && !approval_kit_says("alerts: 0"));
        CHECK_EQ_U64(test, approval_kit_calls(), 0u);
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
        CHECK(test, !held_late_alerts(test, HELD_LATE_POST) && !approval_kit_says("posts_not_sent") && !approval_kit_says("posts_held"));
        held_late_pass(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 1u);
    }
}

static void t_held_late_a_post_refused_for_its_day_says_so_in_waiting(ctest_t *test) {
    editorial_rule_quiet_date date = {0};
    held_late_open(test);
    approval_kit_schedule(test, HELD_LATE_BOT, POSTING_BENCH_START_UTC + 90);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), HELD_LATE_BOT, 0u), EVSTEP_DONE);
    held_late_wait(test, 1u);
    date.local_day = rules_local_day(&posting_bench_rules(approval_kit_bench())->zone, POSTING_BENCH_START_UTC + 90);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_QUIET_DATE_SET, &date, sizeof date), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), HELD_LATE_BOT, 1u), EVSTEP_DONE);
    held_late_pass(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says(" state=failed action=show reason=not sent: its day was made a quiet day while it waited to leave date="));
    CHECK_EQ_U64(test, approval_kit_calls(), 0u);
}

static void held_late_correction(ctest_t *test) {
    static const char online[] = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
    approval_kit_open(test, HELD_LATE_BOT, HELD_LATE_CAN_BOTH);
    approval_kit_schedule(test, HELD_LATE_BOT, POSTING_BENCH_START_UTC + 50);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, online);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), HELD_LATE_BOT, 0u), EVSTEP_DONE);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Doors open at ten.\"") && approval_kit_approve(test));
    held_late_pass(test);
    CHECK(test, held_late_alerts(test, " count=1 reason=1 approved correction waits, because the channel is switched off action=switch_set "));
}

static void held_late_switch_on(ctest_t *test, uint32_t calls) {
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), HELD_LATE_BOT, 1u), EVSTEP_DONE);
    held_late_pass(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
}

static void t_held_late_a_new_text_takes_the_promise_back(ctest_t *test) {
    held_late_correction(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, "") || approval_kit_says("Refused"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Doors open at eleven.\""));
    held_late_pass(test);
    CHECK(test, !held_late_alerts(test, "approved correction waits"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(" state=draft "));
}

static void t_held_late_a_moved_event_takes_the_promise_back(ctest_t *test) {
    held_late_correction(test);
    approval_kit_event(test, APPROVAL_KIT_START + 86400, 1);
    held_late_pass(test);
    CHECK(test, held_late_alerts(test, " count=1 reason=1 approved text does not go out, also when the channel runs again: it needs another text or a new"
                                       " yes action=waiting do=look at waiting and do what its row says\n"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(" state=stale ts=") && approval_kit_says(" action=show "));
    held_late_switch_on(test, 1u);
}

static void t_held_late_a_correction_with_its_yes_leaves(ctest_t *test) {
    held_late_correction(test);
    held_late_switch_on(test, 2u);
}

CTEST_SUITE("posting_held_late",
            {"a_new_text_takes_the_promise_back", t_held_late_a_new_text_takes_the_promise_back},
            {"a_moved_event_takes_the_promise_back", t_held_late_a_moved_event_takes_the_promise_back},
            {"a_correction_with_its_yes_leaves", t_held_late_a_correction_with_its_yes_leaves},
            {"is_told_until_it_is_withdrawn", t_held_late_is_told_until_it_is_withdrawn},
            {"is_told_until_it_is_planned_again", t_held_late_is_told_until_it_is_planned_again},
            {"a_post_refused_for_its_day_says_so_in_waiting", t_held_late_a_post_refused_for_its_day_says_so_in_waiting})
