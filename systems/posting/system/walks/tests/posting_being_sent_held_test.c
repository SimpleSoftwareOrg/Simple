#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

enum { HELD_PAUSE_S = 1500, HELD_BEFORE_S = 300, HELD_TURNS = 20 };

static const char HELD_NOW[] = "it is being sent right now";

static void held_zone_changes(ctest_t *test) {
    const editorial_rule_zone_set zone = {.std_offset_s = 10800, .dst_offset_s = 10800};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone), EVSTEP_DONE);
}

static void held_pass_to(int64_t when) {
    while (walk_clock() < when) walk_pass(when - walk_clock() > 60 ? 60u : 1u);
}

static void held_neighbour_is_put_off(ctest_t *test) {
    const e2e_answer_spec busy = {.status = 429, .exchanged = 1, .body = "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":1500}}"};
    uint32_t asked = approval_kit_count(CHANNELS_OUTCALL_REQUEST);
    CHECK(test, walk_act(test, 't'));
    for (int turn = 0; turn < HELD_TURNS && approval_kit_count(CHANNELS_OUTCALL_REQUEST) == asked; turn++) {
        CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 1), EVSTEP_DONE);
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
    }
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_OUTCALL_REQUEST), asked + 1u);
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &busy), EVSTEP_DONE);
    walk_read_log();
}

static void held_open(ctest_t *test) {
    const int64_t due = POSTING_BENCH_START_UTC + WALK_LATER_S;
    uint32_t started;
    CHECK(test, walk_play(test, "2Z"));
    held_pass_to(due - HELD_BEFORE_S);
    held_neighbour_is_put_off(test);
    started = approval_kit_count(CHANNELS_STARTED);
    held_pass_to(due + 30);
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_STARTED), started + 1u);
    CHECK_EQ_U64(test, walk_now()->call.is_open, 0);
    held_zone_changes(test);
    walk_pass(1u);
}

static void held_ends(ctest_t *test) {
    held_pass_to(walk_clock() + HELD_PAUSE_S);
    walk_settle(test);
}

static void t_a_call_that_has_not_left_is_not_waited_for(ctest_t *test) {
    held_open(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says("state=stale") && !approval_kit_says(HELD_NOW));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says(" kind=approval_lost "));
}

static void held_one_message(ctest_t *test) {
    held_ends(test);
    CHECK_EQ_U64(test, walk_online(), 1);
    CHECK_EQ_U64(test, walk_now()->message_count, 1);
    CHECK_EQ_U64(test, walk_now()->messages[0].text, walk_now()->draft_text);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && !approval_kit_says("takes back the post that is online"));
}

static void held_no_plan_before_the_pause_ends(ctest_t *test) {
    CHECK(test, !walk_act(test, 'p') && approval_kit_says("Not planned: "));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(" state=approved "));
    CHECK(test, !approval_kit_says(" action=schedule "));
}

static void t_a_text_approved_in_the_pause_goes_out_alone(ctest_t *test) {
    static const char *const ACTS[] = {"a", "ea", "wea"};
    for (size_t index = 0; index < 6u; index++) {
        held_open(test);
        for (const char *act = ACTS[index % 3u]; *act != '\0'; act++) CHECK(test, walk_act(test, *act));
        if (index < 3u) held_no_plan_before_the_pause_ends(test);
        held_ends(test);
        CHECK_EQ_U64(test, walk_now()->message_count, 0);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(" action=schedule "));
        CHECK(test, walk_act(test, 'p'));
        held_one_message(test);
    }
}

static int64_t held_leaves_at(ctest_t *test) {
    uint32_t gone;
    held_open(test);
    gone = approval_kit_count(CHANNELS_OUTCALL_GO);
    for (int turn = 0; turn < 2 * HELD_PAUSE_S && approval_kit_count(CHANNELS_OUTCALL_GO) == gone; turn++) walk_pass(1u);
    CHECK(test, approval_kit_count(CHANNELS_OUTCALL_GO) > gone);
    return walk_clock();
}

static void t_an_approval_as_the_pause_ends_gives_one_message(ctest_t *test) {
    static const char *const ACTS[] = {"ap", "eap"};
    const int64_t leaves = held_leaves_at(test);
    for (int index = 0; index < 8; index++) {
        held_open(test);
        held_pass_to(leaves - 2 + index / 2);
        for (const char *act = ACTS[index % 2]; *act != '\0'; act++) (void)walk_act(test, *act);
        held_ends(test);
        CHECK_EQ_U64(test, walk_online(), 1);
        CHECK_EQ_U64(test, walk_now()->message_count, 1);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && !approval_kit_says("takes back the post that is online"));
    }
}

static void t_a_post_withdrawn_in_the_pause_stays_away(ctest_t *test) {
    held_open(test);
    CHECK(test, walk_act(test, 'w'));
    CHECK(test, !approval_kit_says(HELD_NOW));
    held_ends(test);
    CHECK_EQ_U64(test, walk_now()->message_count, 0);
}

CTEST_SUITE("posting_being_sent_held",
            {"a_call_that_has_not_left_is_not_waited_for", t_a_call_that_has_not_left_is_not_waited_for},
            {"a_text_approved_in_the_pause_goes_out_alone", t_a_text_approved_in_the_pause_goes_out_alone},
            {"an_approval_as_the_pause_ends_gives_one_message", t_an_approval_as_the_pause_ends_gives_one_message},
            {"a_post_withdrawn_in_the_pause_stays_away", t_a_post_withdrawn_in_the_pause_stays_away})
