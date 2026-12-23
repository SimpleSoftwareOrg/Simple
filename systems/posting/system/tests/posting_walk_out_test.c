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
    static const char *const STORIES[] = {"nTdl", "ncdl", "nOdl", "nTdO"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) CHECK(test, walk_is_clean(test, STORIES[index]));
    out_lists_say(test, "nTdl", "alerts: 0 ", "waiting: 0\n");
    out_lists_say(test, "ncdl", "alerts: 0 ", "waiting: 0\n");
    out_lists_say(test, "nOdl", "alerts: 0 ", "waiting: 0\n");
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

static void t_a_correction_that_cannot_go_out_keeps_its_row(ctest_t *test) {
    out_ends_with_text(test, "nlead", 0);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("alerts: 1 ") && approval_kit_says("Simple has changed nothing: the old post is still online"));
    CHECK(test, approval_kit_says("; channel 1 has no default destination action=route_ids_set route_id=0 channel=1 do=set it"));
    CHECK(test, !approval_kit_says("remove") && !approval_kit_says("withdraw") && !approval_kit_says("by hand in"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says("waiting: 1\n") && approval_kit_says(" rev=2 ch=1 state=failed "));
    CHECK(test, walk_play(test, "nlead") && !walk_act(test, 'c'));
}

static void t_a_failed_correction_goes_out_after_its_step(ctest_t *test) {
    static const char STEPS[] = "eacl";
    out_ends_with_text(test, "nlead", 0);
    CHECK(test, walk_act(test, 'U'));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && !approval_kit_says("route_ids_set") && !approval_kit_says("remove"));
    for (size_t index = 0; STEPS[index] != 0; index++) CHECK(test, walk_act(test, STEPS[index]));
    walk_settle(test);
    CHECK_EQ_U64(test, walk_online(), 1u);
    CHECK_EQ_U64(test, walk_now()->messages[0].text, 2u);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 "));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("waiting: 0\n"));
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

CTEST_SUITE("posting_walk_out",
            {"a_post_that_is_out_asks_for_nothing", t_a_post_that_is_out_asks_for_nothing},
            {"a_new_text_keeps_its_row", t_a_new_text_keeps_its_row},
            {"a_lost_correction_keeps_its_row", t_a_lost_correction_keeps_its_row},
            {"a_correction_that_cannot_go_out_keeps_its_row", t_a_correction_that_cannot_go_out_keeps_its_row},
            {"a_failed_correction_goes_out_after_its_step", t_a_failed_correction_goes_out_after_its_step},
            {"a_correction_on_its_way_arrives", t_a_correction_on_its_way_arrives},
            {"a_post_that_never_left_keeps_its_row", t_a_post_that_never_left_keeps_its_row})
