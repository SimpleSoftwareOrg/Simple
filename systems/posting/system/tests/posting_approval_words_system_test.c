#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    WORDS_BOT = 1,
    WORDS_GOOGLE = 3,
    WORDS_SOON = POSTING_BENCH_START_UTC + 50,
    WORDS_LATER = POSTING_BENCH_START_UTC + 5000,
    WORDS_CAN_EDIT = EDITORIAL_CHAN_CAN_EDIT
};

static const char WORDS_LIVE[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char WORDS_AT_NOW[] = ",\"at\":\"now\"";
static const char WORDS_NEW_TEXT[] = ",\"text\":\"Second text\"";

static char words_first_reply[8192];

static void words_plan(ctest_t *test, uint8_t channel) {
    approval_kit_open(test, channel, 0);
    approval_kit_schedule(test, channel, WORDS_LATER);
}

static void words_go_live(ctest_t *test) {
    approval_kit_open(test, WORDS_BOT, WORDS_CAN_EDIT);
    approval_kit_schedule(test, WORDS_BOT, WORDS_SOON);
    approval_kit_run_to_call(test);
    approval_kit_answer(test, WORDS_LIVE);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void words_shown(ctest_t *test, const char *needle) {
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says(needle));
}

static void words_not_planned(ctest_t *test, const char *needle) {
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, WORDS_AT_NOW));
    CHECK(test, approval_kit_says(needle));
}

static void t_show_prints_the_address_before_approval(ctest_t *test) {
    approval_kit_open(test, WORDS_GOOGLE, 0);
    approval_kit_draft(test, WORDS_GOOGLE);
    words_shown(test, "state: draft");
    CHECK(test, approval_kit_says("button: https://www.example.test/events/winter-show-01-15/\n"));
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, WORDS_AT_NOW));
}

static void t_changed_address_shows_old_and_new(ctest_t *test) {
    static const char both[] = "the button's address changed from https://www.example.test/events/winter-show-01-15/ to"
                               " https://www.example.test/shows/winter-show-01-15/ after this post was approved. To post it"
                               " after all, call edit, then approve, then schedule.";
    words_plan(test, WORDS_GOOGLE);
    approval_kit_address(test, APPROVAL_KIT_OTHER_BASE);
    words_shown(test, both);
    CHECK(test, approval_kit_says("state: stale"));
    words_not_planned(test, both);
}

static void t_moved_event_shows_both_times(ctest_t *test) {
    static const char both[] = "the event was moved from Friday, 15 January 2027 at 12:00 to Friday, 15 January 2027 at 13:00"
                               " after this post was written. To post it after all, call edit, then approve, then schedule.";
    words_plan(test, WORDS_GOOGLE);
    approval_kit_event(test, APPROVAL_KIT_START + 3600, 1);
    words_shown(test, both);
    words_not_planned(test, both);
}

static void t_cancelled_removed_and_hidden_read_differently(ctest_t *test) {
    words_plan(test, WORDS_GOOGLE);
    approval_kit_event(test, APPROVAL_KIT_START, 3);
    words_shown(test, "not sent: the event was cancelled.");
    words_not_planned(test, "Not planned: the event was cancelled");
    words_plan(test, WORDS_GOOGLE);
    approval_kit_remove_event(test);
    words_shown(test, "not sent: the event is no longer in the calendar.");
    words_not_planned(test, "Not planned: the event is no longer in the calendar");
    words_plan(test, WORDS_GOOGLE);
    approval_kit_event(test, APPROVAL_KIT_START, 0);
    words_shown(test, "not sent: the event is not published in the calendar.");
    words_not_planned(test, "Not planned: the event is not published in the calendar.");
}

static void t_edit_then_approve_sends_with_the_new_address(ctest_t *test) {
    words_plan(test, WORDS_GOOGLE);
    approval_kit_address(test, APPROVAL_KIT_OTHER_BASE);
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, WORDS_NEW_TEXT));
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, WORDS_AT_NOW));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "https://www.example.test/shows/winter-show-01-15/"));
}

static void t_edit_then_approve_sends_at_the_new_time(ctest_t *test) {
    words_plan(test, WORDS_GOOGLE);
    approval_kit_event(test, APPROVAL_KIT_START + 3600, 1);
    approval_kit_run_to_call(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, WORDS_NEW_TEXT));
    CHECK(test, approval_kit_approve(test));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SCHEDULE, WORDS_AT_NOW));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void t_approval_in_the_old_form_asks_again(ctest_t *test) {
    static const char old_form[] = "this post was approved before an approval covered the event's time and the button's"
                                   " address. To post it after all, call edit, then approve, then schedule.";
    static const char first[] = "the button's address. To post it after all, call withdraw, then edit, then approve, then schedule.";
    approval_kit_open(test, WORDS_GOOGLE, 0);
    approval_kit_draft(test, WORDS_GOOGLE);
    approval_kit_approve_in_the_old_form();
    words_not_planned(test, first);
    words_shown(test, old_form);
    CHECK(test, approval_kit_says("state: stale"));
    words_not_planned(test, old_form);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
}

static void t_stale_is_written_once(ctest_t *test) {
    words_plan(test, WORDS_GOOGLE);
    approval_kit_address(test, APPROVAL_KIT_OTHER_BASE);
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    approval_kit_restart(test);
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_STALE), 1);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_STALE_WANTED), 1);
}

static void t_restart_shows_the_same_words(ctest_t *test) {
    words_plan(test, WORDS_GOOGLE);
    approval_kit_address(test, APPROVAL_KIT_OTHER_BASE);
    words_shown(test, "the button's address changed from ");
    memcpy(words_first_reply, approval_kit_reply(), strlen(approval_kit_reply()) + 1u);
    approval_kit_restart(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK_EQ_STR(test, approval_kit_reply(), words_first_reply);
}

static void t_new_title_stops_every_channel(ctest_t *test) {
    words_plan(test, WORDS_GOOGLE);
    approval_kit_name(test, "Winter Show, new cast");
    words_shown(test, "a picture, the event's title or its end is no longer the approved one.");
    approval_kit_open(test, WORDS_BOT, 0);
    approval_kit_schedule(test, WORDS_BOT, WORDS_SOON);
    approval_kit_name(test, "Winter Show, new cast");
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    words_shown(test, "a picture, the event's title or its end is no longer the approved one.");
}

static void words_edit_is_no_send(ctest_t *test, const char *why) {
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, WORDS_NEW_TEXT));
    CHECK(test, approval_kit_approve(test));
    words_not_planned(test, why);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/editMessageCaption"));
    approval_kit_answer(test, WORDS_LIVE);
    approval_kit_event(test, APPROVAL_KIT_START, 1);
    words_not_planned(test, "Not planned: this post is online with this text since ");
    CHECK(test, approval_kit_says(", and a second one is not sent. To correct it call edit; to take it down call withdraw; for another post call compose."));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
}

static void t_edit_of_a_cancelled_live_post_is_no_send(ctest_t *test) {
    words_go_live(test);
    approval_kit_event(test, APPROVAL_KIT_START, 3);
    words_shown(test, "online: this post is live and stays online as it is. Changed since then: the event was cancelled."
                      " If it should not stay online, delete it there by hand, then call resolve as `alerts` says.");
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    words_edit_is_no_send(test, "Not planned: the event was cancelled.");
}

static void t_moved_live_post_can_be_edited(ctest_t *test) {
    words_go_live(test);
    approval_kit_event(test, APPROVAL_KIT_START + 3600, 1);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_ATTENTION_NEEDED), 1);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_EDIT, WORDS_NEW_TEXT));
    CHECK(test, approval_kit_approve(test));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 2);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/editMessageCaption"));
}

static void t_live_post_alert_names_both_addresses(ctest_t *test) {
    words_go_live(test);
    approval_kit_address(test, APPROVAL_KIT_OTHER_BASE);
    for (uint32_t round = 0; round < 3; round++) approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_ATTENTION_NEEDED), 1);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("the address behind the button of a live post changed; edit and approve it"));
    CHECK(test, approval_kit_says("button_address=changed from https://www.example.test/events/winter-show-01-15/ to"
                                  " https://www.example.test/shows/winter-show-01-15/"));
}

CTEST_SUITE("posting_approval_words_system",
            {"show_prints_the_address_before_approval", t_show_prints_the_address_before_approval},
            {"changed_address_shows_old_and_new", t_changed_address_shows_old_and_new},
            {"moved_event_shows_both_times", t_moved_event_shows_both_times},
            {"cancelled_removed_and_hidden_read_differently", t_cancelled_removed_and_hidden_read_differently},
            {"edit_then_approve_sends_with_the_new_address", t_edit_then_approve_sends_with_the_new_address},
            {"edit_then_approve_sends_at_the_new_time", t_edit_then_approve_sends_at_the_new_time},
            {"approval_in_the_old_form_asks_again", t_approval_in_the_old_form_asks_again},
            {"stale_is_written_once", t_stale_is_written_once},
            {"restart_shows_the_same_words", t_restart_shows_the_same_words},
            {"new_title_stops_every_channel", t_new_title_stops_every_channel},
            {"edit_of_a_cancelled_live_post_is_no_send", t_edit_of_a_cancelled_live_post_is_no_send},
            {"moved_live_post_can_be_edited", t_moved_live_post_can_be_edited},
            {"live_post_alert_names_both_addresses", t_live_post_alert_names_both_addresses})
