#include <string.h>

#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/posting/system/tests/posting_place_kit.h"

enum { ALERT_BOT = 1, ALERT_SOON = POSTING_BENCH_START_UTC + 50, ALERT_MOVE_S = 3600,
       ALERT_CAN_EDIT = EDITORIAL_CHAN_CAN_EDIT, ALERT_CAN_DELETE = EDITORIAL_CHAN_CAN_DELETE,
       ALERT_CANCELLED = 3, ALERT_HIDDEN = 4 };

static const char ALERT_LIVE[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";

static const char ALERT_DELETED[] = "{\"ok\":true,\"result\":true}";

static void alert_go_live(ctest_t *test, uint16_t flags) {
    approval_kit_open(test, ALERT_BOT, flags);
    approval_kit_schedule(test, ALERT_BOT, ALERT_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, ALERT_LIVE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void alert_move(ctest_t *test, int64_t start_utc) {
    approval_kit_event(test, start_utc, 1);
    approval_kit_run_to_call(test);
}

static bool alert_says(ctest_t *test, const char *reason, const char *step) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    return approval_kit_says(reason) && approval_kit_says(step);
}

static void alert_send_again(ctest_t *test, uint32_t calls) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Second text\""));
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "Second text"));
}

static void t_a_new_version_is_approved_and_the_alert_ends(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_EDIT | ALERT_CAN_DELETE);
    alert_move(test, APPROVAL_KIT_START + ALERT_MOVE_S);
    CHECK(test, alert_says(test, " reason=the event of a live post changed: its start, from 2027-01-15 12:00 to 2027-01-15 13:00;"
                                 " the old text is still online ",
                           " action=show post_id=10000000000000000000000000000029 do=a new version is ready: look at it with show,"
                           " then approve it"));
    CHECK(test, !approval_kit_says("by hand") && !approval_kit_says("action=withdraw"));
    CHECK(test, approval_kit_approve(test));
    CHECK(test, alert_says(test, "the old text is still online", " do=nothing, the new version is approved and replaces"));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    approval_kit_answer(test, ALERT_LIVE);
    CHECK(test, alert_says(test, "alerts: 0 ", ""));
}

static void t_a_second_move_still_names_the_start_that_is_online(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_EDIT);
    alert_move(test, APPROVAL_KIT_START + ALERT_MOVE_S);
    alert_move(test, APPROVAL_KIT_START + 2 * ALERT_MOVE_S);
    approval_kit_restart(test);
    CHECK(test, alert_says(test, "its start, from 2027-01-15 12:00 to 2027-01-15 14:00", " action=show "));
}

static void alert_drafted_live(ctest_t *test) {
    editorial_route_set rule = place_kit_rule(1, 0);
    approval_kit_open(test, ALERT_BOT, ALERT_CAN_EDIT);
    CHECK_EQ_I64(test, e2e_plain_rule(approval_kit_bench(), ALERT_BOT, 0), EVSTEP_DONE);
    place_kit_ids(test, 0, PLACE_KIT_MAIN);
    place_kit_drafting_on(test, 1);
    place_kit_route(test, &rule);
    place_kit_event(test, 1, 0, 0);
    CHECK(test, place_kit_drafted_approve(test));
    CHECK(test, place_kit_drafted_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    approval_kit_answer(test, ALERT_LIVE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
}

static void t_a_change_without_a_new_start_names_none(ctest_t *test) {
    alert_drafted_live(test);
    approval_kit_name(test, "Winter Ball");
    approval_kit_run_to_call(test);
    CHECK(test, alert_says(test, " reason=the event of a live post changed; the old text is still online ",
                           " do=a new version is ready: look at it with show, then approve it"));
}

static void t_a_channel_that_cannot_edit_deletes_and_sends_anew(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_DELETE);
    alert_move(test, APPROVAL_KIT_START + ALERT_MOVE_S);
    CHECK(test, alert_says(test, " to 2027-01-15 13:00; the old text is still online ",
                           " action=show post_id=10000000000000000000000000000029 do=this channel cannot change a post that is online;"
                           " if its text is wrong, call withdraw to take it down, then edit, approve and schedule it"));
    CHECK(test, !approval_kit_says("by hand"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    approval_kit_answer(test, ALERT_DELETED);
    CHECK(test, alert_says(test, "alerts: 0 ", ""));
    alert_send_again(test, 3);
}

static void t_by_hand_only_where_the_channel_can_do_nothing(ctest_t *test) {
    alert_go_live(test, 0);
    alert_move(test, APPROVAL_KIT_START + ALERT_MOVE_S);
    CHECK(test, alert_says(test, "; the old text is still online ",
                           " do=this channel cannot change a post that is online; if its text is wrong, remove it by hand in the channel"
                           " and call withdraw, then edit, approve and schedule it: it goes out as a new post"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    alert_send_again(test, 2);
}

static void t_a_hidden_event_leaves_the_choice(ctest_t *test) {
    static const char hidden[] = " reason=the event is hidden in the calendar; its post is still online ";
    alert_go_live(test, ALERT_CAN_DELETE);
    approval_kit_event(test, APPROVAL_KIT_START, ALERT_HIDDEN);
    CHECK(test, alert_says(test, hidden, " do=if it should not stay online, call withdraw to take it down"));
    alert_go_live(test, 0);
    approval_kit_event(test, APPROVAL_KIT_START, ALERT_HIDDEN);
    CHECK(test, alert_says(test, hidden, " do=this channel cannot delete a post; if it should not stay online, remove it by hand"));
}

static void t_a_cancelled_event_is_taken_down_or_named(ctest_t *test) {
    alert_go_live(test, ALERT_CAN_DELETE);
    approval_kit_event(test, APPROVAL_KIT_START, ALERT_CANCELLED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, alert_says(test, "alerts: ", "") && !approval_kit_says("by hand"));
    alert_go_live(test, 0);
    approval_kit_event(test, APPROVAL_KIT_START, ALERT_CANCELLED);
    CHECK(test, alert_says(test, "old post remains live; remove it by hand", " action=withdraw "));
}

CTEST_SUITE("posting_live_alert",
            {"a_new_version_is_approved_and_the_alert_ends", t_a_new_version_is_approved_and_the_alert_ends},
            {"a_second_move_still_names_the_start_that_is_online", t_a_second_move_still_names_the_start_that_is_online},
            {"a_change_without_a_new_start_names_none", t_a_change_without_a_new_start_names_none},
            {"a_channel_that_cannot_edit_deletes_and_sends_anew", t_a_channel_that_cannot_edit_deletes_and_sends_anew},
            {"by_hand_only_where_the_channel_can_do_nothing", t_by_hand_only_where_the_channel_can_do_nothing},
            {"a_hidden_event_leaves_the_choice", t_a_hidden_event_leaves_the_choice},
            {"a_cancelled_event_is_taken_down_or_named", t_a_cancelled_event_is_taken_down_or_named})
