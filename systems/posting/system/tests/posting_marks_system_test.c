#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_composed_kit.h"
#include "systems/posting/system/tests/posting_place_kit.h"

enum { MARKS_BOT = 1, MARKS_LATER = POSTING_BENCH_START_UTC + 6000, MARKS_CAN_EDIT = 1, MARKS_ANSWERS = 3 };

typedef struct marks_step {
    void (*set)(ctest_t *test, uint8_t second);
    const char *words;
} marks_step;

typedef struct marks_live_row {
    const char *live;
    const char *edit;
    uint8_t channel;
    uint8_t reserved[7];
} marks_live_row;

static const char MARKS_AGAIN[] = " To post it after all, approve it again, then call schedule.";
static const char MARKS_ANEW[] = " To post it after all, call withdraw, then edit, then approve, then schedule.";
static const char MARKS_AT_LATER[] = ",\"due_utc\":1800006000";
static const char MARKS_NEW_TEXT[] = ",\"text\":\"Come and dance with us\"";
static const char MARKS_NEW_PICTURE[] = ",\"text\":\"Come and dance with us\",\"images\":[\"wide\"]";
static const char MARKS_NO_RULE[] = "no rule sends this event to this channel any more (its brand or kind changed, or the rule was switched off)."
                                    " To post it all the same, write it with compose.";

static void marks_zone(ctest_t *test, uint8_t second) {
    editorial_rule_zone_set zone = {.std_offset_s = second != 0 ? 3600 : 7200, .dst_offset_s = second != 0 ? 3600 : 7200};
    CHECK_EQ_I64(test, posting_bench_step(approval_kit_bench(), EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone), EVSTEP_DONE);
}

static void marks_place(ctest_t *test, uint8_t second) {
    if (second != 0) approval_kit_move_place(test);
    else approval_kit_address(test, APPROVAL_KIT_BASE);
}

static void marks_story(ctest_t *test, uint8_t second) {
    CHECK_EQ_I64(test, e2e_set_route_story(approval_kit_bench(), 0, MARKS_BOT, second), EVSTEP_DONE);
}

static void marks_base(ctest_t *test, uint8_t second) {
    const char *base = second != 0 ? "https://media.example.test" : "https://media.example.test/";
    CHECK_EQ_I64(test, e2e_set_image_base(approval_kit_bench(), base), EVSTEP_DONE);
}

static void marks_prefix(ctest_t *test, uint8_t second) {
    CHECK_EQ_I64(test, e2e_set_image_prefix(approval_kit_bench(), MARKS_BOT, second != 0 ? "as=jpeg/" : ""), EVSTEP_DONE);
}

static const marks_step MARKS_STEPS[] = {
    {marks_place, "after this post was approved, the place this post goes to was changed on "},
    {marks_story, "after this post was approved, it would now go out as a story, not a feed post."},
    {marks_base, "after this post was approved, the picture folder was changed."},
    {marks_prefix, "after this post was approved, the prefix of this channel's picture addresses was changed."},
    {marks_zone, "after this post was approved, the time zone was changed."}
};

static bool marks_show(ctest_t *test, const char *words) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    return approval_kit_says(words);
}

static void marks_plan(ctest_t *test) {
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, MARKS_AT_LATER));
}

static void marks_run_late(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), EDITORIAL_CLOCK_TICK, 6100u - approval_kit_bench()->tick_at_s), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), 1), EVSTEP_DONE);
}

static void marks_open(ctest_t *test, bool composed) {
    approval_kit_open(test, MARKS_BOT, 0);
    if (!composed) {
        approval_kit_draft(test, MARKS_BOT);
        return;
    }
    composed_kit_draft(test, MARKS_BOT);
    CHECK_EQ_I64(test, composed_kit_picture("https://media.example.test/poster.jpg"), EVSTEP_DONE);
}

static void marks_one_step(ctest_t *test, const marks_step *step, bool composed) {
    marks_open(test, composed);
    marks_plan(test);
    step->set(test, 0);
    CHECK(test, !marks_show(test, "not sent: "));
    step->set(test, 1);
    CHECK_EQ_STR(test, marks_show(test, step->words) ? step->words : approval_kit_reply(), step->words);
    CHECK(test, approval_kit_says(MARKS_ANEW));
    CHECK(test, !approval_kit_says("approve it again"));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, MARKS_AT_LATER));
    step->set(test, 0);
    approval_kit_run_to_call(test);
    CHECK(test, marks_show(test, MARKS_AGAIN));
    CHECK(test, approval_kit_says("state: stale"));
    step->set(test, 1);
    marks_plan(test);
    marks_run_late(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void t_a_changed_setting_asks_for_a_new_approval_and_no_edit(ctest_t *test) {
    for (size_t index = 0; index < sizeof MARKS_STEPS / sizeof MARKS_STEPS[0]; index++) {
        marks_one_step(test, &MARKS_STEPS[index], false);
        if (MARKS_STEPS[index].set == marks_place) CHECK(test, place_kit_went_to(PLACE_KIT_OTHER));
    }
}

static void t_a_hand_written_post_asks_again_too(ctest_t *test) {
    for (size_t index = 0; index < sizeof MARKS_STEPS / sizeof MARKS_STEPS[0]; index++) {
        if (MARKS_STEPS[index].set != marks_prefix) marks_one_step(test, &MARKS_STEPS[index], true);
    }
}

static bool marks_alert_says(ctest_t *test, const char *reason, const char *action) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says("kind=approval_lost") && approval_kit_says(reason) && approval_kit_says(action);
}

static void t_the_alert_names_the_changed_setting(ctest_t *test) {
    for (size_t index = 0; index < sizeof MARKS_STEPS / sizeof MARKS_STEPS[0]; index++) {
        marks_open(test, false);
        marks_plan(test);
        MARKS_STEPS[index].set(test, 1);
        approval_kit_run_to_call(test);
        CHECK(test, marks_alert_says(test, MARKS_STEPS[index].words, " action=approve post_id="));
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
        CHECK(test, approval_kit_says(" state=stale ") && approval_kit_says(" action=approve "));
        marks_plan(test);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
        CHECK(test, !approval_kit_says("kind=approval_lost"));
    }
}

static void marks_drafted(ctest_t *test, uint8_t flags, uint8_t extra_brands) {
    editorial_route_set rule = place_kit_rule(extra_brands != 0 ? 3 : 1, flags);
    approval_kit_open(test, MARKS_BOT, 0);
    CHECK_EQ_I64(test, e2e_plain_rule(approval_kit_bench(), MARKS_BOT, 0), EVSTEP_DONE);
    place_kit_ids(test, 0, PLACE_KIT_MAIN);
    place_kit_drafting_on(test, 1);
    place_kit_route(test, &rule);
    place_kit_event(test, 1, extra_brands, 0);
    CHECK(test, place_kit_drafted_approve(test));
    CHECK(test, place_kit_drafted_schedule(test));
}

static void marks_no_rule(ctest_t *test) {
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says(MARKS_NO_RULE));
    CHECK(test, !place_kit_drafted_approve(test));
    CHECK(test, approval_kit_says(MARKS_NO_RULE));
    CHECK(test, !place_kit_drafted_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    CHECK(test, approval_kit_says(MARKS_NO_RULE));
    CHECK(test, marks_alert_says(test, "reason=no rule sends this event to this channel any more", " action=withdraw post_id="));
}

static void t_an_event_no_rule_wants_any_more_stays_here(ctest_t *test) {
    editorial_route_set off = place_kit_rule(1, 0);
    marks_drafted(test, EDITORIAL_ROUTE_EXTRA_BRANDS, 4);
    place_kit_event(test, 1, 0, 0);
    marks_no_rule(test);
    marks_drafted(test, 0, 0);
    place_kit_event(test, 2, 0, 0);
    marks_no_rule(test);
    marks_drafted(test, 0, 0);
    place_kit_event(test, 1, 0, 1);
    marks_no_rule(test);
    marks_drafted(test, 0, 0);
    off.enabled = 0;
    place_kit_route(test, &off);
    marks_no_rule(test);
}

static void t_a_brand_without_a_place_is_refused_until_it_has_one(ctest_t *test) {
    editorial_route_set other = place_kit_rule(2, 0);
    editorial_route_set own = place_kit_rule(1, 0);
    own.route_id = 2;
    marks_open(test, false);
    place_kit_route(test, &other);
    place_kit_ids(test, 1, PLACE_KIT_OTHER);
    CHECK(test, !approval_kit_approve(test));
    CHECK(test, approval_kit_says("Not approved: this channel has places for brand 2, but none for brand 1; set one, or choose another"
                                  " channel."));
    place_kit_route(test, &own);
    place_kit_ids(test, 2, PLACE_KIT_MAIN);
    marks_plan(test);
    CHECK(test, marks_show(test, "place: goes to the place set for brand 1 (chat ending in 7776), as a feed post\n"));
    marks_run_late(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, place_kit_went_to(PLACE_KIT_MAIN));
}

static const marks_live_row MARKS_LIVE[] = {
    {.channel = 1, .edit = "/editMessageCaption",
     .live = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}"},
    {.channel = 3, .edit = "updateMask=summary",
     .live = "{\"name\":\"accounts/100001/locations/200002/localPosts/post-abc_1\",\"state\":\"LIVE\"}"},
    {.channel = 4, .edit = "Come%20and%20dance%20with%20us", .live = "{\"id\":\"500000000001\",\"post_id\":\"100000000001_500000000002\"}"}
};

static void marks_go_live(ctest_t *test, const marks_live_row *row, uint16_t flags) {
    approval_kit_open(test, row->channel, flags);
    approval_kit_schedule(test, row->channel, POSTING_BENCH_START_UTC + 50);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, row->live);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
}

static void marks_poster(ctest_t *test) {
    const e2e_image_spec poster = {"poster", "https://media.example.test/newposter.jpg"};
    CHECK_EQ_I64(test, e2e_seed_event_images(approval_kit_bench(), APPROVAL_KIT_EVENT, &poster, 1), EVSTEP_DONE);
}

static void t_a_live_post_is_corrected_without_its_picture(ctest_t *test) {
    for (size_t index = 0; index < sizeof MARKS_LIVE / sizeof MARKS_LIVE[0]; index++) {
        marks_go_live(test, &MARKS_LIVE[index], MARKS_CAN_EDIT);
        approval_kit_event(test, APPROVAL_KIT_START + 3600, 1);
        marks_poster(test);
        approval_kit_run_to_call(test);
        CHECK(test, marks_show(test, "online: this post is live. After the approval the message online changes to the text below; until the"
                                     " change has gone out, it stays as it is. If the text online is right, do not approve this one.\n"));
        CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_EDIT, MARKS_NEW_PICTURE));
        CHECK(test, approval_kit_says("Refused: this post is live, and this channel cannot change the picture of a live post."));
        CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, MARKS_NEW_TEXT));
        CHECK(test, marks_show(test, "picture: stays as it is online: this channel cannot change the picture of a live post."));
        CHECK(test, approval_kit_approve(test));
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 2);
        CHECK_EQ_STR(test, e2e_area_has_request_text(approval_kit_bench(), MARKS_LIVE[index].edit) ? "" : MARKS_LIVE[index].edit, "");
        CHECK(test, !e2e_area_has_request_text(approval_kit_bench(), "newposter"));
    }
}

static void t_a_withdrawn_live_post_goes_out_as_new_with_the_new_picture(ctest_t *test) {
    marks_go_live(test, &MARKS_LIVE[0], MARKS_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    marks_poster(test);
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_run_to_call(test);
    approval_kit_answer(test, "{\"ok\":true,\"result\":true}");
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, MARKS_NEW_TEXT));
    marks_plan(test);
    marks_run_late(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 3);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/sendPhoto"));
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "newposter"));
}

static void t_a_channel_that_cannot_delete_says_so_at_the_plan(ctest_t *test) {
    marks_go_live(test, &MARKS_LIVE[0], MARKS_CAN_EDIT);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, MARKS_NEW_TEXT));
    CHECK(test, approval_kit_approve(test));
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, MARKS_AT_LATER));
    CHECK(test, approval_kit_says("This channel cannot take a post down, so the approved text goes to the post that is online. To send a new"
                                  " one, write it with compose."));
    marks_run_late(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/editMessageCaption"));
}

static void marks_approve_in_period(ctest_t *test) {
    char args[320];
    const char *found;
    CHECK(test, marks_show(test, "content_hash: "));
    found = strstr(approval_kit_reply(), "content_hash: ");
    if (found == NULL) return;
    (void)snprintf(args, sizeof args, "{\"from_utc\":1,\"to_utc\":4102444800,\"items\":[{\"post_id\":"
                   "\"100000000000000000000000000000%02x\",\"content_hash\":\"%.64s\"}]}", APPROVAL_KIT_EVENT,
                   found + strlen("content_hash: "));
    (void)approval_kit_tool(test, POSTING_TOOL_APPROVE_PERIOD, args);
}

static void t_a_marked_post_is_approved_on_its_own_not_in_a_period(ctest_t *test) {
    marks_open(test, false);
    marks_approve_in_period(test);
    CHECK(test, approval_kit_says("approved=1 refused=0"));
    marks_story(test, 1);
    approval_kit_run_to_call(test);
    marks_approve_in_period(test);
    CHECK(test, approval_kit_says("approved=0 refused=1") && approval_kit_says(" refused: after this post was approved, it would now go out as a story, "
                                                                             "not a feed post. approve_period does not take such a post: "
                                                                             "call show, then approve it on its own."));
    CHECK_EQ_U64(test, approval_kit_post()->state, EDITORIAL_POST_STALE_STATE);
    marks_plan(test);
    CHECK_EQ_U64(test, approval_kit_post()->revision, 2);
}

CTEST_SUITE("posting_marks_system",
            {"a_marked_post_is_approved_on_its_own_not_in_a_period", t_a_marked_post_is_approved_on_its_own_not_in_a_period},
            {"a_changed_setting_asks_for_a_new_approval_and_no_edit", t_a_changed_setting_asks_for_a_new_approval_and_no_edit},
            {"a_hand_written_post_asks_again_too", t_a_hand_written_post_asks_again_too},
            {"the_alert_names_the_changed_setting", t_the_alert_names_the_changed_setting},
            {"an_event_no_rule_wants_any_more_stays_here", t_an_event_no_rule_wants_any_more_stays_here},
            {"a_brand_without_a_place_is_refused_until_it_has_one", t_a_brand_without_a_place_is_refused_until_it_has_one},
            {"a_live_post_is_corrected_without_its_picture", t_a_live_post_is_corrected_without_its_picture},
            {"a_withdrawn_live_post_goes_out_as_new_with_the_new_picture", t_a_withdrawn_live_post_goes_out_as_new_with_the_new_picture},
            {"a_channel_that_cannot_delete_says_so_at_the_plan", t_a_channel_that_cannot_delete_says_so_at_the_plan})
