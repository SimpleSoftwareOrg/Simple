#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_composed_kit.h"
#include "systems/posting/system/tests/posting_place_kit.h"

enum { NOWHERE_DUE_S = 600, NOWHERE_LATE_S = 3600, NOWHERE_TOO_LATE_S = 40000, NOWHERE_LEAD_S = 1800, NOWHERE_BEGUN_S = 7300, NOWHERE_SOON_S = 60 };

static const char NOWHERE_PICTURE[] = "https://media.example.test/poster.jpg";
static const char NOWHERE_SAID[] = "This post goes nowhere yet and is not sent: channel 1 has no default destination. An owner sets it with"
                                   " route_ids_set, route_id 0 and channel 1; the approval then still holds.\nApproved post ";
static const char NOWHERE_ROW[] = " reason=this post goes nowhere: channel 1 has no default destination action=route_ids_set route_id=0 channel=1 ";

static const char NOWHERE_LIVE[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static void nowhere_pass(uint32_t seconds) {
    (void)e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, seconds);
    (void)e2e_tick_channels(approval_kit_bench(), 1);
    (void)e2e_tick_channels(approval_kit_bench(), 1);
}

static bool nowhere_list_says(ctest_t *test, uint16_t tool, const char *needle) {
    CHECK(test, approval_kit_tool(test, tool, "{}"));
    return approval_kit_says(needle);
}

static void nowhere_expect_named(ctest_t *test, bool is_named) {
    CHECK_EQ_U64(test, nowhere_list_says(test, POSTING_TOOL_ALERTS, NOWHERE_ROW), is_named);
    CHECK_EQ_U64(test, approval_kit_says("alerts: 1 "), is_named);
    CHECK_EQ_U64(test, nowhere_list_says(test, POSTING_TOOL_WAITING, NOWHERE_ROW), is_named);
    CHECK_EQ_U64(test, approval_kit_says("waiting: 1\n"), is_named);
    CHECK_EQ_U64(test, nowhere_list_says(test, POSTING_TOOL_WAITING_ALL, "no_destination count=1 "), is_named);
}

static void nowhere_open(ctest_t *test, uint8_t kind_mask) {
    editorial_route_set rule = place_kit_rule(0, 0);
    rule.kind_mask = kind_mask;
    approval_kit_open(test, 1, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    place_kit_route(test, &rule);
}

static void nowhere_compose(ctest_t *test) {
    nowhere_open(test, 0);
    composed_kit_draft(test, 1);
    CHECK_EQ_I64(test, composed_kit_picture(NOWHERE_PICTURE), EVSTEP_DONE);
}

static void nowhere_plan(ctest_t *test) {
    char more[64];
    (void)snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)POSTING_BENCH_START_UTC + NOWHERE_DUE_S);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, more));
}

static void nowhere_approve_without_place(ctest_t *test) {
    nowhere_compose(test);
    place_kit_ids(test, 0, "");
    CHECK(test, approval_kit_approve(test));
    CHECK(test, strncmp(approval_kit_reply(), NOWHERE_SAID, sizeof NOWHERE_SAID - 1u) == 0);
}

static void nowhere_expect_one_post(ctest_t *test, const char *place) {
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
    CHECK(test, place_kit_went_to(place));
    nowhere_expect_named(test, false);
    nowhere_pass(NOWHERE_SOON_S);
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
}

static void t_a_post_without_a_place_is_named_from_its_approval_on(ctest_t *test) {
    nowhere_approve_without_place(test);
    nowhere_expect_named(test, true);
    nowhere_plan(test);
    CHECK(test, approval_kit_says("This post goes nowhere yet and is not sent: "));
    CHECK(test, approval_kit_says(" is planned for channel 1") && !approval_kit_says(" goes out on channel 1"));
    nowhere_expect_named(test, true);
    place_kit_ids(test, 0, PLACE_KIT_MAIN);
    CHECK(test, !nowhere_list_says(test, POSTING_TOOL_ALERTS, NOWHERE_ROW));
    CHECK(test, approval_kit_says("alerts: 1 ") && approval_kit_says("kind=planned_key_unknown"));
    CHECK(test, !nowhere_list_says(test, POSTING_TOOL_WAITING, NOWHERE_ROW) && approval_kit_says("waiting: 0\n"));
    CHECK(test, !nowhere_list_says(test, POSTING_TOOL_WAITING_ALL, "no_destination count=1 "));
    nowhere_pass(NOWHERE_DUE_S / 2);
    CHECK_EQ_U64(test, approval_kit_calls(), 0u);
    nowhere_pass(NOWHERE_DUE_S);
    nowhere_expect_one_post(test, PLACE_KIT_MAIN);
}

static void t_ids_on_a_route_nobody_uses_change_nothing(ctest_t *test) {
    nowhere_approve_without_place(test);
    place_kit_ids(test, 1, PLACE_KIT_OWN);
    nowhere_plan(test);
    nowhere_pass(NOWHERE_DUE_S);
    nowhere_expect_named(test, true);
    CHECK_EQ_U64(test, approval_kit_calls(), 0u);
    place_kit_ids(test, 0, PLACE_KIT_MAIN);
    nowhere_pass(NOWHERE_SOON_S);
    nowhere_expect_one_post(test, PLACE_KIT_MAIN);
}

static void t_a_place_set_a_little_late_sends_the_post_once(ctest_t *test) {
    nowhere_approve_without_place(test);
    nowhere_plan(test);
    nowhere_pass(NOWHERE_LATE_S);
    approval_kit_restart(test);
    nowhere_pass(NOWHERE_SOON_S);
    nowhere_expect_named(test, true);
    CHECK_EQ_U64(test, approval_kit_calls(), 0u);
    approval_kit_set_place(test, PLACE_KIT_MAIN);
    nowhere_pass(NOWHERE_SOON_S);
    nowhere_expect_one_post(test, PLACE_KIT_MAIN);
}

static void t_a_place_set_too_late_sends_nothing(ctest_t *test) {
    static const char why[] = "it has no destination; it was more than 6 h late";
    nowhere_approve_without_place(test);
    nowhere_plan(test);
    nowhere_pass(NOWHERE_TOO_LATE_S);
    CHECK(test, nowhere_list_says(test, POSTING_TOOL_ALERTS, why));
    CHECK(test, approval_kit_says("alerts: 1 "));
    CHECK(test, nowhere_list_says(test, POSTING_TOOL_WAITING, why));
    place_kit_ids(test, 0, PLACE_KIT_MAIN);
    nowhere_pass(NOWHERE_SOON_S);
    CHECK_EQ_U64(test, approval_kit_calls(), 0u);
    CHECK(test, nowhere_list_says(test, POSTING_TOOL_ALERTS, "alert kind=post_missed "));
}

static void t_the_first_place_keeps_the_approval_and_the_next_one_ends_it(ctest_t *test) {
    nowhere_approve_without_place(test);
    nowhere_plan(test);
    place_kit_ids(test, 0, PLACE_KIT_OTHER);
    place_kit_ids(test, 0, PLACE_KIT_MAIN);
    nowhere_pass(NOWHERE_DUE_S);
    CHECK_EQ_U64(test, approval_kit_calls(), 0u);
    CHECK(test, nowhere_list_says(test, POSTING_TOOL_ALERTS, "the place this post goes to was changed"));
}

static void t_a_place_taken_away_after_the_approval_is_told(ctest_t *test) {
    nowhere_compose(test);
    CHECK(test, approval_kit_approve(test));
    nowhere_plan(test);
    place_kit_ids(test, 0, "");
    nowhere_pass(1);
    CHECK(test, nowhere_list_says(test, POSTING_TOOL_ALERTS, "alert kind=approval_lost "));
    CHECK(test, approval_kit_says("the place this post goes to was changed"));
    CHECK(test, approval_kit_approve(test));
    nowhere_plan(test);
    nowhere_pass(NOWHERE_DUE_S);
    nowhere_expect_named(test, true);
    CHECK_EQ_U64(test, approval_kit_calls(), 0u);
}

static void nowhere_let_it_go(ctest_t *test) {
    nowhere_compose(test);
    CHECK(test, approval_kit_approve(test));
    nowhere_plan(test);
    nowhere_pass(NOWHERE_DUE_S);
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
}

static void nowhere_it_is_out(ctest_t *test) {
    approval_kit_answer(test, NOWHERE_LIVE);
    nowhere_pass(NOWHERE_SOON_S);
    CHECK_EQ_I64(test, approval_kit_post()->state, EDITORIAL_POST_STALE_STATE);
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
}

static void t_a_post_that_is_out_asks_for_nothing(ctest_t *test) {
    nowhere_let_it_go(test);
    place_kit_ids(test, 0, "");
    nowhere_it_is_out(test);
    CHECK(test, nowhere_list_says(test, POSTING_TOOL_WAITING, "waiting: 0\n"));
    CHECK(test, nowhere_list_says(test, POSTING_TOOL_ALERTS, "alerts: 0 "));
}

static void t_another_changed_setting_keeps_the_row(ctest_t *test) {
    const editorial_rule_zone_set zone = {.std_offset_s = 3600, .dst_offset_s = 3600};
    nowhere_let_it_go(test);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone), EVSTEP_DONE);
    nowhere_it_is_out(test);
    CHECK(test, nowhere_list_says(test, POSTING_TOOL_WAITING, "waiting: 1\n") && approval_kit_says(" state=stale "));
}

static void t_a_route_without_ids_leads_to_the_same_step(ctest_t *test) {
    nowhere_open(test, 1);
    approval_kit_draft_pictures(test, 1, 1);
    place_kit_ids(test, 0, "");
    CHECK(test, approval_kit_approve(test));
    nowhere_plan(test);
    nowhere_expect_named(test, true);
    place_kit_ids(test, 1, PLACE_KIT_OWN);
    nowhere_pass(NOWHERE_DUE_S);
    nowhere_expect_one_post(test, PLACE_KIT_OWN);
}

static void t_an_event_that_begins_ends_the_wait(ctest_t *test) {
    nowhere_open(test, 1);
    approval_kit_draft_pictures(test, 1, 1);
    place_kit_ids(test, 0, "");
    CHECK(test, approval_kit_approve(test));
    nowhere_plan(test);
    nowhere_pass(NOWHERE_LATE_S);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_MISSED), 0u);
    nowhere_pass(NOWHERE_BEGUN_S - NOWHERE_LATE_S);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_MISSED), 1u);
    place_kit_ids(test, 0, PLACE_KIT_MAIN);
    nowhere_pass(NOWHERE_SOON_S);
    CHECK_EQ_U64(test, approval_kit_calls(), 0u);
}

static void t_the_weekly_batch_names_its_posts_too(ctest_t *test) {
    const editorial_rule_cadence_set rhythm = {.lead_s = NOWHERE_LEAD_S, .max_per_day = 4, .channel = 1, .pref_hour = 11};
    const editorial_rule_week_batch rule = {.channel = 1, .enabled = 1};
    nowhere_compose(test);
    place_kit_ids(test, 0, "");
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_CADENCE_SET, &rhythm, sizeof rhythm), EVSTEP_DONE);
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_WEEK_BATCH_SET, &rule, sizeof rule), EVSTEP_DONE);
    CHECK(test, approval_kit_approve(test));
    nowhere_expect_named(test, true);
    nowhere_pass(NOWHERE_DUE_S * 10);
    nowhere_expect_named(test, true);
    place_kit_ids(test, 0, PLACE_KIT_MAIN);
    nowhere_pass(NOWHERE_SOON_S);
    nowhere_expect_one_post(test, PLACE_KIT_MAIN);
}

CTEST_SUITE("posting_nowhere_system",
            {"a_post_without_a_place_is_named_from_its_approval_on", t_a_post_without_a_place_is_named_from_its_approval_on},
            {"ids_on_a_route_nobody_uses_change_nothing", t_ids_on_a_route_nobody_uses_change_nothing},
            {"a_place_set_a_little_late_sends_the_post_once", t_a_place_set_a_little_late_sends_the_post_once},
            {"a_place_set_too_late_sends_nothing", t_a_place_set_too_late_sends_nothing},
            {"the_first_place_keeps_the_approval", t_the_first_place_keeps_the_approval_and_the_next_one_ends_it},
            {"a_place_taken_away_after_the_approval_is_told", t_a_place_taken_away_after_the_approval_is_told},
            {"a_post_that_is_out_asks_for_nothing", t_a_post_that_is_out_asks_for_nothing},
            {"another_changed_setting_keeps_the_row", t_another_changed_setting_keeps_the_row},
            {"a_route_without_ids_leads_to_the_same_step", t_a_route_without_ids_leads_to_the_same_step},
            {"an_event_that_begins_ends_the_wait", t_an_event_that_begins_ends_the_wait},
            {"the_weekly_batch_names_its_posts_too", t_the_weekly_batch_names_its_posts_too})
