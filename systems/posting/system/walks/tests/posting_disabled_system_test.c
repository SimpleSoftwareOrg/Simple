#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_kit.h"

enum { DISABLED_BY_SET = 0, DISABLED_BY_DESC = 1, DISABLED_WAYS = 2, DISABLED_LIMIT_S = 1800, DISABLED_TURNS = 20 };

static const char DISABLED_WHY[] = "the channel is disabled";
static const char DISABLED_STEP[] = " action=channel_set channel=1 do=enable the channel again";
static const char DISABLED_DELETION[] = " action=channel_set channel=1 do=switch the channel on in its settings with channel_set and switch publishing on "
                                        "with switch_set: then Simple deletes it by itself";
static const char DISABLED_LATE[] = " do=it is more than 30 min late, so it does not go out any more";

static const char DISABLED_QUEUED[] = " action=none do=nothing: Simple sends the post by itself after the pause, if it is not more than 30 min late by "
                                      "then and the channel is still on; to stop it, withdraw it channel=";

static const char DISABLED_QUEUED_LATE[] = " do=it is more than 30 min late, so it does not go out any more: withdraw it, or schedule it for a new "
                                           "time after the pause";

static int disabled_retry_s = 1500;

static int64_t disabled_due(void) {
    return POSTING_BENCH_START_UTC + WALK_LATER_S;
}

static void disabled_set(ctest_t *test, int way, bool is_on) {
    static _Alignas(8) unsigned char room[sizeof(editorial_channel_set) + 4u];
    const editorial_channel_set channel = {.channel = 1, .mode = EDITORIAL_MODE_API, .enabled = is_on ? 1 : 0, .lang_count = 1, .name_bytes = 4};
    const e2e_chan_spec desc = {.channel = 1, .mode = EDITORIAL_MODE_API, .service = 1, .flags = walk_now()->flags, .image_max = 4,
                                .outcome_class = 2, .is_off = is_on ? 0 : 1};
    memcpy(room, &channel, sizeof channel);
    memcpy(room + sizeof channel, "chan", 4);
    if (way == DISABLED_BY_DESC) CHECK_EQ_I64(test, e2e_set_channel(approval_kit_bench(), &desc), EVSTEP_DONE);
    else CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_CHANNEL_SET, room, sizeof room), EVSTEP_DONE);
    walk_read_log();
}

static void disabled_is(ctest_t *test, int way, bool is_on) {
    disabled_set(test, way, is_on);
    walk_now()->is_off = is_on ? 0 : 1;
    if (is_on) CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), 1, 1), EVSTEP_DONE);
    walk_read_log();
}

static void disabled_limit(ctest_t *test) {
    const editorial_missed_limit_set limit = {.limit_s = DISABLED_LIMIT_S};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_MISSED_LIMIT_SET, &limit, sizeof limit), EVSTEP_DONE);
}

static void disabled_pass_to(int64_t when) {
    while (walk_clock() < when && walk_now()->call.is_open == 0) walk_pass(when - walk_clock() > 60 ? 60u : 1u);
}

static void disabled_act(ctest_t *test, const char *letters) {
    for (const char *letter = letters; *letter != '\0'; letter++) CHECK(test, walk_act(test, *letter));
}

static bool disabled_waiting_says(ctest_t *test, const char *why, const char *step) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    return approval_kit_says("waiting: 1\n") && approval_kit_says(why) && approval_kit_says(step);
}

static void disabled_lists_are_empty(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("waiting: 0\n"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}") && !approval_kit_says("channels_disabled"));
}

static void disabled_planned(ctest_t *test, int way) {
    CHECK(test, walk_play(test, "Z"));
    disabled_limit(test);
    if (way < DISABLED_WAYS) disabled_is(test, way, false);
    disabled_pass_to(disabled_due() + 60);
}

static void disabled_deletion_is_named(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 1 "));
    CHECK(test, approval_kit_says(DISABLED_WHY) && approval_kit_says(DISABLED_DELETION));
    CHECK(test, disabled_waiting_says(test, DISABLED_WHY, DISABLED_DELETION));
}

static void t_a_message_that_should_go_is_named(ctest_t *test) {
    static const char ACTS[] = {'w', 'k', 'z'};
    for (size_t index = 0; index < DISABLED_WAYS * sizeof ACTS; index++) {
        const int way = index < sizeof ACTS ? DISABLED_BY_SET : DISABLED_BY_DESC;
        CHECK(test, walk_play(test, "l"));
        disabled_is(test, way, false);
        CHECK(test, walk_act(test, ACTS[index % sizeof ACTS]));
        walk_run();
        disabled_deletion_is_named(test);
        disabled_is(test, way, true);
        walk_run();
        disabled_act(test, "l");
        CHECK_EQ_U64(test, walk_online(), 0);
        disabled_lists_are_empty(test);
    }
}

static void t_the_withdrawal_says_it_at_once(ctest_t *test) {
    CHECK(test, walk_play(test, "l"));
    disabled_is(test, DISABLED_BY_SET, false);
    disabled_act(test, "w");
    CHECK(test, approval_kit_says("The message is still on the channel, and Simple does not delete it now: the channel is disabled."));
    CHECK(test, approval_kit_says("let the channel run again with `channel_set`, then `switch_set`"));
}

static void t_a_correction_that_waits_is_named(ctest_t *test) {
    for (int way = 0; way < DISABLED_WAYS; way++) {
        CHECK(test, walk_play(test, "l"));
        disabled_is(test, way, false);
        disabled_act(test, "ea");
        walk_run();
        CHECK(test, disabled_waiting_says(test, DISABLED_WHY, DISABLED_STEP));
        disabled_is(test, way, true);
        walk_run();
        disabled_act(test, "l");
        CHECK_EQ_U64(test, approval_kit_calls(), 2);
        disabled_lists_are_empty(test);
    }
}

static void t_a_planned_post_is_named_and_goes_when_enabled(ctest_t *test) {
    for (int way = 0; way < DISABLED_WAYS; way++) {
        disabled_planned(test, way);
        CHECK(test, disabled_waiting_says(test, DISABLED_WHY, DISABLED_STEP));
        CHECK(test, approval_kit_says("if it is not more than 30 min late by then"));
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}"));
        CHECK(test, approval_kit_says("channels_disabled count=1 ") && approval_kit_says(" action=channel_set channel=1"));
        disabled_is(test, way, true);
        walk_run();
        disabled_act(test, "l");
        CHECK_EQ_U64(test, walk_online(), 1);
        disabled_lists_are_empty(test);
    }
}

static void t_past_the_limit_it_does_not_promise(ctest_t *test) {
    for (int way = 0; way < DISABLED_WAYS; way++) {
        disabled_planned(test, way);
        disabled_pass_to(disabled_due() + DISABLED_LIMIT_S);
        CHECK(test, disabled_waiting_says(test, DISABLED_WHY, DISABLED_STEP));
        disabled_pass_to(disabled_due() + DISABLED_LIMIT_S + 60);
        CHECK(test, disabled_waiting_says(test, DISABLED_LATE, " action=withdraw post_id="));
        disabled_is(test, way, true);
        walk_run();
        CHECK_EQ_U64(test, approval_kit_calls(), 0);
        CHECK(test, disabled_waiting_says(test, "state=missed", " action=schedule post_id="));
        disabled_planned(test, way);
        disabled_pass_to(disabled_due() + DISABLED_LIMIT_S + 60);
        disabled_act(test, "w");
        disabled_lists_are_empty(test);
    }
}

static void t_disabled_comes_before_every_other_cause(ctest_t *test) {
    disabled_planned(test, DISABLED_BY_SET);
    CHECK(test, disabled_waiting_says(test, DISABLED_WHY, DISABLED_STEP));
    disabled_set(test, DISABLED_BY_SET, true);
    CHECK(test, disabled_waiting_says(test, "the channel is switched off", " action=switch_set channel=1"));
}

static void t_a_planned_post_in_a_pause_is_named(ctest_t *test) {
    const e2e_answer_spec busy = {.status = 429, .exchanged = 1, .body = "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":600}}"};
    disabled_planned(test, DISABLED_WAYS);
    CHECK_EQ_U64(test, walk_now()->call.is_open, 1);
    CHECK_EQ_I64(test, walk_answer_to(walk_now()->call.go_seq, &busy), EVSTEP_DONE);
    walk_now()->call.is_open = 0;
    walk_read_log();
    CHECK(test, disabled_waiting_says(test, "the channel asked for a pause", " action=none do=nothing: Simple sends the post by itself after the pause"));
    disabled_pass_to(walk_clock() + 900);
    CHECK_EQ_U64(test, walk_now()->call.is_open, 1);
    disabled_lists_are_empty(test);
    disabled_act(test, "l");
    disabled_lists_are_empty(test);
}

static void disabled_neighbour_is_put_off(ctest_t *test) {
    static char body[96];
    const e2e_answer_spec busy = {.status = 429, .exchanged = 1, .body = body};
    const uint32_t asked = approval_kit_count(CHANNELS_OUTCALL_REQUEST);
    (void)snprintf(body, sizeof body, "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":%d}}", disabled_retry_s);
    CHECK(test, walk_act(test, 't'));
    for (int turn = 0; turn < DISABLED_TURNS && approval_kit_count(CHANNELS_OUTCALL_REQUEST) == asked; turn++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 1), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    }
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &busy), EVSTEP_DONE);
    walk_read_log();
}

static void disabled_queued(ctest_t *test) {
    CHECK(test, walk_play(test, "2Z"));
    disabled_limit(test);
    disabled_pass_to(disabled_due() - 300);
    disabled_neighbour_is_put_off(test);
    disabled_pass_to(disabled_due() + 60);
    CHECK_EQ_U64(test, walk_now()->call.is_open, 0);
}

static bool disabled_queue_says(ctest_t *test, const char *step) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    return approval_kit_says("ch=1 state=waits, the bot takes no call for this channel now") && approval_kit_says(step);
}

static void disabled_queue_goes_out(ctest_t *test, int64_t latest) {
    disabled_pass_to(latest);
    disabled_act(test, "l");
    CHECK_EQ_U64(test, walk_online(), 1);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && !approval_kit_says("ch=1 state=waits"));
}

static void t_a_call_the_bot_does_not_take_is_named(ctest_t *test) {
    disabled_queued(test);
    CHECK(test, disabled_queue_says(test, DISABLED_QUEUED));
    disabled_queue_goes_out(test, disabled_due() + DISABLED_LIMIT_S);
}

static void disabled_stops(ctest_t *test, int way, bool is_on) {
    if (way < DISABLED_WAYS) disabled_is(test, way, is_on);
    else CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), 1, is_on ? 1u : 0u), EVSTEP_DONE);
}

static void t_a_queued_call_waits_until_the_channel_is_on_again(ctest_t *test) {
    for (int way = 0; way <= DISABLED_WAYS; way++) {
        disabled_queued(test);
        disabled_stops(test, way, false);
        disabled_pass_to(disabled_due() + DISABLED_LIMIT_S - 120);
        CHECK_EQ_U64(test, walk_now()->call.is_open, 0);
        CHECK(test, disabled_waiting_says(test, way < DISABLED_WAYS ? DISABLED_WHY : "the channel is switched off", " action="));
        disabled_stops(test, way, true);
        disabled_queue_goes_out(test, disabled_due() + DISABLED_LIMIT_S);
        disabled_lists_are_empty(test);
    }
}

static void t_a_queued_call_past_the_limit_does_not_leave(ctest_t *test) {
    for (int is_stopped = 0; is_stopped < 2; is_stopped++) {
        disabled_retry_s = 2400;
        disabled_queued(test);
        disabled_retry_s = 1500;
        disabled_pass_to(disabled_due() + DISABLED_LIMIT_S - 30);
        CHECK(test, disabled_queue_says(test, DISABLED_QUEUED));
        disabled_pass_to(disabled_due() + DISABLED_LIMIT_S + 60);
        CHECK(test, disabled_queue_says(test, DISABLED_QUEUED_LATE));
        CHECK(test, approval_kit_says(" action=withdraw post_id="));
        if (is_stopped != 0) disabled_act(test, "w");
        disabled_pass_to(disabled_due() + 2 * DISABLED_LIMIT_S);
        CHECK_EQ_U64(test, walk_now()->call.is_open, 0);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("kind=post_missed subject=44") == (is_stopped == 0));
    }
}

static void disabled_planned_before_the_event(ctest_t *test, int way) {
    char more[48];
    CHECK(test, walk_play(test, "Z"));
    disabled_limit(test);
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)walk_now()->start_utc - 600);
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SCHEDULE, more));
    if (way < DISABLED_WAYS) disabled_is(test, way, false);
    else CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), 1, 0), EVSTEP_DONE);
}

static void t_an_event_that_has_begun_ends_the_promise(ctest_t *test) {
    for (int way = 0; way <= DISABLED_WAYS; way++) {
        disabled_planned_before_the_event(test, way);
        disabled_pass_to(walk_now()->start_utc - 60);
        CHECK(test, disabled_waiting_says(test, " state=waits, ", way < DISABLED_WAYS ? DISABLED_STEP : " action=switch_set channel=1"));
        disabled_pass_to(walk_now()->start_utc + 60);
        CHECK(test, disabled_waiting_says(test, " do=the event has begun, so it does not go out any more: withdraw it", " action=withdraw post_id="));
        disabled_act(test, "w");
        disabled_lists_are_empty(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 0);
    }
}

static void t_a_lost_answer_stays_with_a_person(ctest_t *test) {
    for (int way = 0; way < DISABLED_WAYS; way++) {
        CHECK(test, walk_play(test, "x"));
        disabled_is(test, way, false);
        disabled_pass_to(walk_clock() + 2400);
        CHECK(test, disabled_waiting_says(test, " state=waits_person", " action=resolve"));
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(" action=resolve"));
    }
}

CTEST_SUITE("posting_disabled_system",
            {"a_message_that_should_go_is_named", t_a_message_that_should_go_is_named},
            {"the_withdrawal_says_it_at_once", t_the_withdrawal_says_it_at_once},
            {"a_correction_that_waits_is_named", t_a_correction_that_waits_is_named},
            {"a_planned_post_is_named_and_goes_when_enabled", t_a_planned_post_is_named_and_goes_when_enabled},
            {"past_the_limit_it_does_not_promise", t_past_the_limit_it_does_not_promise},
            {"disabled_comes_before_every_other_cause", t_disabled_comes_before_every_other_cause},
            {"a_planned_post_in_a_pause_is_named", t_a_planned_post_in_a_pause_is_named},
            {"a_call_the_bot_does_not_take_is_named", t_a_call_the_bot_does_not_take_is_named},
            {"a_queued_call_waits_until_the_channel_is_on_again", t_a_queued_call_waits_until_the_channel_is_on_again},
            {"a_queued_call_past_the_limit_does_not_leave", t_a_queued_call_past_the_limit_does_not_leave},
            {"an_event_that_has_begun_ends_the_promise", t_an_event_that_has_begun_ends_the_promise},
            {"a_lost_answer_stays_with_a_person", t_a_lost_answer_stays_with_a_person})
