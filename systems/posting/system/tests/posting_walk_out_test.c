#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_walk_rules.h"

static void out_lists_say(ctest_t *test, const char *story, const char *alerts, const char *waiting) {
    CHECK(test, walk_play(test, story));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says(alerts));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says(waiting));
}

static void t_a_post_that_is_out_asks_for_nothing(ctest_t *test) {
    static const char *const STORIES[] = {"nTdl", "ncdl", "nOdl"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) CHECK(test, walk_is_clean(test, STORIES[index]));
    out_lists_say(test, "nTdl", "alerts: 0 ", "waiting: 0\n");
    out_lists_say(test, "ncdl", "alerts: 0 ", "waiting: 0\n");
    out_lists_say(test, "nOdl", "alerts: 0 ", "waiting: 0\n");
}

static void t_a_post_that_did_not_arrive_keeps_its_row(ctest_t *test) {
    out_lists_say(test, "nTdOf", "alert kind=approval_lost ", " rev=1 ch=1 state=stale ");
    CHECK(test, approval_kit_says(" action=approve "));
    CHECK(test, walk_is_clean(test, "nTdOf"));
    out_lists_say(test, "nTdOx", "alert kind=pub_wait ", " state=waits_person action=resolve ");
    CHECK(test, walk_is_clean(test, "nTdOx"));
}

static void out_put_off(ctest_t *test, const char *story) {
    const e2e_answer_spec busy = {.status = 429, .exchanged = 1,
                                  .body = "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":600}}"};
    CHECK(test, walk_play(test, story));
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &busy), EVSTEP_DONE);
    walk_now()->call.is_open = 0;
}

static void out_names_the_approval(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alert kind=approval_lost "));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(" rev=1 ch=1 state=stale "));
    CHECK(test, approval_kit_says(" action=approve "));
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
}

static void t_a_post_the_channel_put_off_keeps_its_row(ctest_t *test) {
    out_put_off(test, "nTdO");
    out_names_the_approval(test);
    walk_run();
    out_names_the_approval(test);
    out_put_off(test, "nTd");
    walk_run();
    out_names_the_approval(test);
}

static void t_a_new_text_keeps_its_row(ctest_t *test) {
    out_lists_say(test, "ncdle", "alert kind=draft_wait ", " rev=2 ch=1 state=draft ");
    CHECK(test, approval_kit_says(" action=approve "));
    out_lists_say(test, "nTdle", "alert kind=draft_wait ", " rev=2 ch=1 state=draft ");
}

static void t_a_lost_correction_keeps_its_row(ctest_t *test) {
    static const char *const STORIES[] = {"nleaxd", "nleacdx"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        out_lists_say(test, STORIES[index], "alert kind=pub_wait ", " rev=2 ch=1 state=waits_person action=resolve ");
        CHECK(test, walk_is_clean(test, STORIES[index]));
    }
}

static void out_ends_with_text(ctest_t *test, const char *story, uint32_t text) {
    CHECK(test, walk_play(test, story));
    walk_settle(test);
    CHECK_EQ_U64(test, walk_online(), 1u);
    CHECK_EQ_U64(test, walk_now()->messages[0].text, text);
}

static void out_alert_names_the_destination(ctest_t *test) {
    static const char *const SAID[] = {
        "alerts: 1 ", "Simple has changed nothing: the old post is still online", ", to the one it had when the post went out at 2027-01-15 10:0",
        "; channel 1 has no default destination action=route_ids_set route_id=0 channel=1 do=set it"};
    static const char *const NOT_SAID[] = {"remove", "withdraw", "by hand in"};
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    for (size_t index = 0; index < sizeof SAID / sizeof SAID[0]; index++) CHECK(test, approval_kit_says(SAID[index]));
    for (size_t index = 0; index < sizeof NOT_SAID / sizeof NOT_SAID[0]; index++) CHECK(test, !approval_kit_says(NOT_SAID[index]));
}

static void t_a_correction_that_cannot_go_out_keeps_its_row(ctest_t *test) {
    out_ends_with_text(test, "nlead", 0);
    out_alert_names_the_destination(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says("waiting: 1\n"));
    CHECK(test, approval_kit_says(" rev=2 ch=1 state=failed "));
    CHECK(test, walk_play(test, "nlead"));
    CHECK(test, !walk_act(test, 'c'));
}

static void out_follow_the_step(ctest_t *test) {
    static const char STEPS[] = "Ueacl";
    for (size_t index = 0; STEPS[index] != 0; index++) CHECK(test, walk_act(test, STEPS[index]));
    walk_settle(test);
}

static void t_a_failed_correction_goes_out_after_its_step(ctest_t *test) {
    out_ends_with_text(test, "nlead", 0);
    out_follow_the_step(test);
    CHECK_EQ_U64(test, walk_online(), 1u);
    CHECK_EQ_U64(test, walk_now()->messages[0].text, 2u);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("alerts: 0 "));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says("waiting: 0\n"));
}

static void t_a_correction_on_its_way_arrives(ctest_t *test) {
    out_ends_with_text(test, "nleacd", 1);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("waiting: 0\n"));
}

static void t_a_post_that_never_left_keeps_its_row(ctest_t *test) {
    CHECK(test, walk_play(test, "nd"));
    walk_settle(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says(" rev=1 ch=1 state=stale ") && approval_kit_says(" action=approve "));
}

static void t_a_post_that_waits_for_its_week_says_both(ctest_t *test) {
    static const char *const SAID[] = {" state=held action=resolve pub_id=", " reason=held for the week's batch: 1 of 2 approved; it goes nowhere yet:"
                                       " channel 1 has no default destination. An owner sets it with route_ids_set, route_id 0 and channel 1"};
    CHECK(test, walk_play(test, "QpldweN"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    for (size_t index = 0; index < sizeof SAID / sizeof SAID[0]; index++) CHECK(test, approval_kit_says(SAID[index]));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alert kind=no_destination "));
    CHECK(test, approval_kit_says("; the post also waits for the other posts of its week"));
    CHECK(test, !approval_kit_says("then the post goes out at its time"));
}

CTEST_SUITE("posting_walk_out",
            {"a_post_that_is_out_asks_for_nothing", t_a_post_that_is_out_asks_for_nothing},
            {"a_post_that_did_not_arrive_keeps_its_row", t_a_post_that_did_not_arrive_keeps_its_row},
            {"a_post_the_channel_put_off_keeps_its_row", t_a_post_the_channel_put_off_keeps_its_row},
            {"a_new_text_keeps_its_row", t_a_new_text_keeps_its_row},
            {"a_lost_correction_keeps_its_row", t_a_lost_correction_keeps_its_row},
            {"a_correction_that_cannot_go_out_keeps_its_row", t_a_correction_that_cannot_go_out_keeps_its_row},
            {"a_failed_correction_goes_out_after_its_step", t_a_failed_correction_goes_out_after_its_step},
            {"a_correction_on_its_way_arrives", t_a_correction_on_its_way_arrives},
            {"a_post_that_never_left_keeps_its_row", t_a_post_that_never_left_keeps_its_row},
            {"a_post_that_waits_for_its_week_says_both", t_a_post_that_waits_for_its_week_says_both})
