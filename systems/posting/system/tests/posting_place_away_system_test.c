#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_place_kit.h"

enum { AWAY_DUE_S = 600, AWAY_SOON_S = 60, AWAY_LEAD_S = 1800 };

static const char AWAY_ROW[] = " reason=this post goes nowhere: channel 1 has no default destination action=route_ids_set route_id=0 channel=1"
                               " do=set it with route_ids_set, route_id 0 and channel 1, then look at it with show, approve it and schedule it"
                               " again; or withdraw it";

static void away_pass(uint32_t seconds) {
    (void)e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, seconds);
    (void)e2e_tick_channels(approval_kit_bench(), 1);
    (void)e2e_tick_channels(approval_kit_bench(), 1);
}

static bool away_list_says(ctest_t *test, uint16_t tool, const char *needle) {
    CHECK(test, approval_kit_tool(test, tool, "{}"));
    return approval_kit_says(needle);
}

static void away_plan(ctest_t *test) {
    char more[64];
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)POSTING_BENCH_START_UTC + AWAY_DUE_S);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, more));
}

static void away_approve(ctest_t *test) {
    approval_kit_open(test, 1, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    approval_kit_draft_pictures(test, 1, 1);
    CHECK(test, approval_kit_approve(test));
}

static void away_take_the_place(ctest_t *test) {
    place_kit_ids(test, 0, "");
    away_pass(1);
    CHECK_EQ_I64(test, approval_kit_post()->state, EDITORIAL_POST_STALE_STATE);
}

static void away_expect_waiting(ctest_t *test) {
    CHECK(test, away_list_says(test, POSTING_TOOL_WAITING, "waiting: 1\n"));
    CHECK(test, approval_kit_says(" state=stale ") && approval_kit_says(AWAY_ROW));
    CHECK(test, away_list_says(test, POSTING_TOOL_WAITING_ALL, "no_destination count=1 "));
}

static void t_a_planned_post_names_the_place_that_went_away(ctest_t *test) {
    away_approve(test);
    away_plan(test);
    away_take_the_place(test);
    away_expect_waiting(test);
    CHECK(test, away_list_says(test, POSTING_TOOL_ALERTS, "alerts: 1 "));
    CHECK(test, approval_kit_says("alert kind=approval_lost ") && approval_kit_says("the place this post goes to was changed on "));
    CHECK(test, approval_kit_says(" action=route_ids_set ") && !approval_kit_says("button"));
}

static void t_a_post_without_a_time_is_named_in_both_lists(ctest_t *test) {
    away_approve(test);
    away_take_the_place(test);
    away_expect_waiting(test);
    CHECK(test, away_list_says(test, POSTING_TOOL_ALERTS, "alerts: 1 "));
    CHECK(test, approval_kit_says("alert kind=no_destination ") && approval_kit_says(AWAY_ROW));
}

static void t_the_named_step_leads_to_one_post(ctest_t *test) {
    away_approve(test);
    away_plan(test);
    away_take_the_place(test);
    approval_kit_set_place(test, PLACE_KIT_MAIN);
    CHECK(test, away_list_says(test, POSTING_TOOL_WAITING, " state=stale ") && approval_kit_says(" action=approve "));
    CHECK(test, away_list_says(test, POSTING_TOOL_ALERTS, " action=approve "));
    CHECK(test, approval_kit_approve(test));
    away_plan(test);
    away_pass(AWAY_DUE_S);
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
    CHECK(test, place_kit_went_to(PLACE_KIT_MAIN));
    CHECK(test, away_list_says(test, POSTING_TOOL_ALERTS, "alerts: 0 "));
}

static void t_an_approval_before_the_button_is_known_says_so(ctest_t *test) {
    away_approve(test);
    away_take_the_place(test);
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_says("; the approval then still holds. If the post gets a button with it, the approval ends, and `waiting` names the"
                                  " post again.\n"));
    approval_kit_set_place(test, PLACE_KIT_MAIN);
    away_pass(AWAY_SOON_S);
    CHECK(test, away_list_says(test, POSTING_TOOL_WAITING, " state=stale "));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, "") && approval_kit_says("the button's address changed from none to "));
    CHECK(test, approval_kit_says("call edit, then approve"));
    CHECK_EQ_U64(test, approval_kit_calls(), 0u);
}

static void t_a_post_of_a_waiting_week_is_named_in_both_lists(ctest_t *test) {
    const editorial_rule_cadence_set rhythm = {.lead_s = AWAY_LEAD_S, .max_per_day = 4, .channel = 1, .pref_hour = 11};
    const editorial_rule_week_batch rule = {.channel = 1, .enabled = 1};
    approval_kit_open(test, 1, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_CADENCE_SET, &rhythm, sizeof rhythm), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_WEEK_BATCH_SET, &rule, sizeof rule), EVSTEP_DONE);
    approval_kit_draft_pictures(test, 1, 1);
    CHECK(test, approval_kit_approve(test));
    away_take_the_place(test);
    away_expect_waiting(test);
    CHECK(test, away_list_says(test, POSTING_TOOL_ALERTS, " action=route_ids_set "));
}

CTEST_SUITE("posting_place_away_system",
            {"a_planned_post_names_the_place_that_went_away", t_a_planned_post_names_the_place_that_went_away},
            {"a_post_without_a_time_is_named_in_both_lists", t_a_post_without_a_time_is_named_in_both_lists},
            {"the_named_step_leads_to_one_post", t_the_named_step_leads_to_one_post},
            {"an_approval_before_the_button_is_known_says_so", t_an_approval_before_the_button_is_known_says_so},
            {"a_post_of_a_waiting_week_is_named_in_both_lists", t_a_post_of_a_waiting_week_is_named_in_both_lists})
