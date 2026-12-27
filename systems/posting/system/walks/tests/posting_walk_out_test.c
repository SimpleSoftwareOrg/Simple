#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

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
    CHECK(test, approval_kit_says(" action=route_ids_set "));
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

static void out_names_the_place(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alert kind=approval_lost "));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says(" rev=1 ch=1 state=stale "));
    CHECK(test, approval_kit_says(" action=route_ids_set "));
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
}

static void t_a_post_the_channel_put_off_keeps_its_row(ctest_t *test) {
    out_put_off(test, "nTdO");
    out_names_the_place(test);
    walk_run();
    out_names_the_place(test);
    out_put_off(test, "nTd");
    walk_run();
    out_names_the_place(test);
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
    CHECK(test, approval_kit_says(" rev=2 ch=1 state=approved reason=this channel has another destination since then"));
    CHECK(test, approval_kit_says(" action=route_ids_set route_id=0 channel=1 do=set it"));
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
    CHECK(test, approval_kit_says(" rev=1 ch=1 state=stale ") && approval_kit_says(" action=route_ids_set "));
}

static void t_a_post_that_waits_for_its_week_says_both(ctest_t *test) {
    static const char *const SAID[] = {" state=held action=approve", " reason=held for the week's batch: 1 of 2 approved; it goes nowhere yet:"
                                       " channel 1 has no default destination. An owner sets it with route_ids_set, route_id 0 and channel 1"};
    CHECK(test, walk_play(test, "QplwledN"));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    for (size_t index = 0; index < sizeof SAID / sizeof SAID[0]; index++) CHECK(test, approval_kit_says(SAID[index]));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alert kind=no_destination "));
    CHECK(test, approval_kit_says("; the post also waits for the other posts of its week"));
    CHECK(test, !approval_kit_says("then the post goes out at its time"));
}

static void t_a_place_that_goes_away_names_itself(ctest_t *test) {
    static const char *const STORIES[] = {"d", "Zd", "hd", "Wd", "WBd", "WNd", "QdO", "2QdO", "2QtdO"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) CHECK(test, walk_is_clean(test, STORIES[index]));
}

static void out_lists_are_empty(ctest_t *test, int32_t from_start, uint32_t more) {
    const bool nothing_waits = approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("waiting: 0\n");
    const bool nothing_rings = approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}") && approval_kit_says("alerts: 0 ");
    CHECK(test, nothing_waits && nothing_rings);
    if (!nothing_waits || !nothing_rings) (void)fprintf(stderr, "the place went away %d s after the start and %u s\n", (int)from_start, (unsigned)more);
}

static void out_place_goes_away_at(ctest_t *test, int32_t from_start, uint32_t more) {
    CHECK(test, walk_play(test, "n"));
    walk_pass((uint32_t)(walk_now()->start_utc + from_start - walk_clock()));
    if (more > 0) walk_pass(more);
    CHECK(test, walk_act(test, 'd') && walk_act(test, 'l'));
    walk_settle(test);
    out_lists_are_empty(test, from_start, more);
}

static void t_a_place_that_goes_away_during_the_send_asks_for_nothing(ctest_t *test) {
    static const int32_t MOMENTS[] = {-3600, -1, 0, 1, 2, 20};
    for (size_t index = 0; index < sizeof MOMENTS / sizeof MOMENTS[0]; index++) {
        for (uint32_t more = 0; more < 3u; more++) out_place_goes_away_at(test, MOMENTS[index], more);
    }
}

static void out_time_zone_changes(ctest_t *test) {
    const editorial_rule_zone_set zone = {.std_offset_s = 10800, .dst_offset_s = 10800};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone), EVSTEP_DONE);
}

static void out_picture_folder_changes(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_set_image_base(approval_kit_bench(), "https://media.example.test/other"), EVSTEP_DONE);
}

static void out_show_calls_it_sent(ctest_t *test) {
    CHECK(test, walk_act(test, 'v'));
    CHECK(test, approval_kit_says("content_hash: "));
    CHECK(test, !approval_kit_says("not sent: "));
}

static void out_is_withdrawn_after(ctest_t *test, const char *story, void (*change)(ctest_t *test)) {
    CHECK(test, walk_play(test, story));
    CHECK_EQ_U64(test, walk_online(), 1);
    change(test);
    CHECK(test, walk_act(test, 'w'));
    out_show_calls_it_sent(test);
    walk_settle(test);
    CHECK_EQ_U64(test, walk_online(), 0);
    out_show_calls_it_sent(test);
}

static void t_a_withdrawn_post_was_sent_whatever_changed_before(ctest_t *test) {
    static const char *const WITH_PICTURES[] = {"cl", "3cl", "4cl"};
    out_is_withdrawn_after(test, "ncl", out_time_zone_changes);
    for (size_t index = 0; index < sizeof WITH_PICTURES / sizeof WITH_PICTURES[0]; index++) {
        out_is_withdrawn_after(test, WITH_PICTURES[index], out_time_zone_changes);
        out_is_withdrawn_after(test, WITH_PICTURES[index], out_picture_folder_changes);
    }
}

static void t_walk_a_lost_edit_right_ends_the_old_sheet(ctest_t *test) {
    static const char *const STORIES[] = {"cweDalvC", "cwevDlC", "cwevDCl", "WNBcweDalvC", "lDwevC", "leacDwevC"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        CHECK(test, !walk_act(test, 'b') && approval_kit_says("content hash does not match the current text"));
        CHECK(test, walk_act(test, 'v') && walk_act(test, 'b'));
    }
}

static void t_walk_a_changed_destination_ends_the_old_sheet(ctest_t *test) {
    static const char *const STORIES[][2] = {{"nwevV", "the destination changed since this post was shown"},
                                             {"nlevV", "the destination changed since this post was shown"},
                                             {"nlevd", "content hash does not match the current text"}};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        uint32_t calls;
        CHECK(test, walk_play(test, STORIES[index][0]));
        calls = approval_kit_calls();
        CHECK(test, !walk_act(test, 'b') && approval_kit_says(STORIES[index][1]));
        (void)walk_act(test, 'p');
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), calls);
    }
}

CTEST_SUITE("posting_walk_out",
            {"a_changed_destination_ends_the_old_sheet", t_walk_a_changed_destination_ends_the_old_sheet},
            {"a_lost_edit_right_ends_the_old_sheet", t_walk_a_lost_edit_right_ends_the_old_sheet},
            {"a_post_that_is_out_asks_for_nothing", t_a_post_that_is_out_asks_for_nothing},
            {"a_post_that_did_not_arrive_keeps_its_row", t_a_post_that_did_not_arrive_keeps_its_row},
            {"a_post_the_channel_put_off_keeps_its_row", t_a_post_the_channel_put_off_keeps_its_row},
            {"a_place_that_goes_away_during_the_send_asks_for_nothing", t_a_place_that_goes_away_during_the_send_asks_for_nothing},
            {"a_place_that_goes_away_names_itself", t_a_place_that_goes_away_names_itself},
            {"a_withdrawn_post_was_sent_whatever_changed_before", t_a_withdrawn_post_was_sent_whatever_changed_before},
            {"a_new_text_keeps_its_row", t_a_new_text_keeps_its_row},
            {"a_lost_correction_keeps_its_row", t_a_lost_correction_keeps_its_row},
            {"a_correction_that_cannot_go_out_keeps_its_row", t_a_correction_that_cannot_go_out_keeps_its_row},
            {"a_failed_correction_goes_out_after_its_step", t_a_failed_correction_goes_out_after_its_step},
            {"a_correction_on_its_way_arrives", t_a_correction_on_its_way_arrives},
            {"a_post_that_never_left_keeps_its_row", t_a_post_that_never_left_keeps_its_row},
            {"a_post_that_waits_for_its_week_says_both", t_a_post_that_waits_for_its_week_says_both})
