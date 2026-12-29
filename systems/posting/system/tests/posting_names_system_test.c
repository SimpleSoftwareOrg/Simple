#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/system/tests/posting_names_kit.h"

static void t_a_named_night_that_moves_takes_the_yes(ctest_t *test) {
    posting_names_kit_start_named(test);
    CHECK(test, approval_kit_says(" or to the event named in `events` holds this post until it is approved again"));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_NAMES_SET), 1);
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says(" for this post, and also Winter Show on Sunday, 14 February 2027 at 12:00, no others."));
    posting_names_kit_plan(test);
    approval_kit_event(test, POSTING_NAMES_FAR + 3600, POSTING_NAMES_PUBLISHED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, posting_names_kit_alerts_say(test, "Winter Show: was Sunday, 14 February 2027 at 12:00, now "));
    posting_names_kit_send(test);
}

static void t_a_night_that_is_not_named_is_not_followed(ctest_t *test) {
    posting_names_kit_start_bare(test);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_NAMES_SET), 0);
    posting_names_kit_plan(test);
    approval_kit_event(test, POSTING_NAMES_FAR + 3600, POSTING_NAMES_PUBLISHED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static const char NAMES_ASKED[] =
    "The text speaks of Sunday, 14 February 2027. If the calendar has an event on that day, name it with `events`, or nobody is told when it changes.\n";

static void t_a_text_that_names_a_night_nobody_follows_is_asked_about(ctest_t *test) {
    char more[160];
    posting_names_kit_start_bare(test);
    CHECK(test, !approval_kit_says("The text speaks of"));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Party on 14.02\""));
    CHECK(test, approval_kit_says(NAMES_ASKED));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("The text speaks of Sunday, 14 February 2027."));
    (void)snprintf(more, sizeof more, ",\"text\":\"Party on 14.02\"%s", posting_names_kit_events());
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, more));
    CHECK(test, !approval_kit_says("The text speaks of"));
}

static void t_the_question_stands_before_a_text_that_is_shown(ctest_t *test) {
    posting_names_kit_start_bare(test);
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Party\\ton 14.02\""));
    CHECK(test, approval_kit_says(NAMES_ASKED));
    CHECK(test, approval_kit_says("changes.\nchanged: 1 tab became a space.\nThe text as stored:\nParty on 14.02"));
}

static void t_a_hidden_night_has_to_leave_the_list(ctest_t *test) {
    posting_names_kit_start_named(test);
    approval_kit_event(test, POSTING_NAMES_FAR, POSTING_NAMES_HIDDEN);
    CHECK(test, !posting_names_kit_approve(test));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("the post names an event that is not published in the calendar ("));
    CHECK(test, approval_kit_says("Publish it there, or take it out of the post"));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets are out\",\"events\":[]"));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_NAMES_SET), 2);
    posting_names_kit_send(test);
}

static void t_a_removed_night_has_to_leave_the_list(ctest_t *test) {
    posting_names_kit_start_named(test);
    approval_kit_remove_event(test);
    CHECK(test, !posting_names_kit_approve(test));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("the post names an event that was removed from the calendar ("));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets are out\""));
    CHECK(test, !posting_names_kit_approve(test));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets are out\",\"events\":[]"));
    posting_names_kit_send(test);
}

static void t_a_correction_online_asks_the_same(ctest_t *test) {
    posting_names_kit_start_named(test);
    posting_names_kit_send(test);
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets at the door\""));
    approval_kit_event(test, POSTING_NAMES_FAR, POSTING_NAMES_HIDDEN);
    CHECK(test, !posting_names_kit_approve(test));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("the post names an event that is not published in the calendar"));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets at the door\",\"events\":[]"));
    CHECK(test, posting_names_kit_approve(test));
}

static void t_a_named_night_is_watched_after_the_week_is_over(ctest_t *test) {
    posting_names_kit_start_named(test);
    posting_names_kit_send(test);
    CHECK_EQ_I64(test, posting_bench_tick(approval_kit_bench(), 9 * 86400), EVSTEP_DONE);
    approval_kit_restart(test);
    approval_kit_event(test, POSTING_NAMES_FAR, POSTING_NAMES_CANCELLED);
    CHECK(test, posting_names_kit_alerts_say(test, "kind=week_changed"));
    CHECK(test, approval_kit_says("Winter Show: was Sunday, 14 February 2027 at 12:00, now cancelled"));
}

static void t_a_list_given_later_starts_from_what_is_true_then(ctest_t *test) {
    static char more[128];
    posting_names_kit_start_bare(test);
    approval_kit_event(test, POSTING_NAMES_FAR + 3600, POSTING_NAMES_PUBLISHED);
    (void)snprintf(more, sizeof more, ",\"text\":\"Tickets are out\"%s", posting_names_kit_events());
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, more));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("and also Winter Show on Sunday, 14 February 2027 at 13:00, no others."));
    CHECK(test, !approval_kit_says("Changed since this text was written or approved"));
    posting_names_kit_plan(test);
    approval_kit_event(test, POSTING_NAMES_FAR, POSTING_NAMES_PUBLISHED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
}

static void t_a_sheet_ends_when_a_named_night_moves(ctest_t *test) {
    static char sheet[96];
    const char *found;
    posting_names_kit_start_named(test);
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""));
    found = strstr(approval_kit_reply(), "content_hash: ");
    CHECK(test, found != NULL);
    if (found == NULL) return;
    (void)snprintf(sheet, sizeof sheet, ",\"content_hash\":\"%.64s\"", found + 14);
    approval_kit_event(test, POSTING_NAMES_FAR + 3600, POSTING_NAMES_PUBLISHED);
    CHECK(test, !posting_names_kit_tool(test, POSTING_TOOL_APPROVE, sheet));
    CHECK(test, posting_names_kit_approve(test));
}

static bool names_refused(ctest_t *test, const char *events, const char *why) {
    const uint32_t before = approval_kit_count(EDITORIAL_POST_DRAFTED);
    const bool is_taken = posting_names_kit_compose(test, events);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_DRAFTED), before);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_NAMES_SET), 0);
    return !is_taken && approval_kit_says(why);
}

static void t_a_wrong_list_stores_nothing(ctest_t *test) {
    static char events[128];
    posting_names_kit_open(test);
    CHECK(test, names_refused(test, ",\"events\":\"all\"", "Refused: events must be a list of at most 8 event ids"));
    CHECK(test, names_refused(test, ",\"events\":[\"12\"]", "Refused: events must be a list of at most 8 event ids"));
    (void)snprintf(events, sizeof events, ",\"events\":[\"%s\",\"%s\"]", posting_names_night, posting_names_night);
    CHECK(test, names_refused(test, events, "none twice"));
    CHECK(test, names_refused(test, ",\"events\":[\"00000000000000000000000000000001\"]", "is not in the calendar."));
    approval_kit_event(test, POSTING_NAMES_FAR, POSTING_NAMES_HIDDEN);
    CHECK(test, names_refused(test, posting_names_kit_events(), "is not published in the calendar. Publish it there first."));
    approval_kit_remove_event(test);
    CHECK(test, names_refused(test, posting_names_kit_events(), "was removed from the calendar."));
    approval_kit_event(test, APPROVAL_KIT_START - 86400, POSTING_NAMES_PUBLISHED);
    CHECK(test, names_refused(test, posting_names_kit_events(), "is over."));
}

static void t_a_post_of_an_event_takes_no_list(ctest_t *test) {
    static char more[128];
    posting_names_kit_open(test);
    approval_kit_draft(test, 1u);
    (void)snprintf(more, sizeof more, ",\"text\":\"Come early\"%s", posting_names_kit_events());
    CHECK(test, !approval_kit_post_tool(test, POSTING_TOOL_EDIT, more));
    CHECK(test, approval_kit_says("Refused: this post is about one event and follows it already"));
}

CTEST_SUITE("posting_names_system", {"a_named_night_that_moves_takes_the_yes", t_a_named_night_that_moves_takes_the_yes},
            {"a_night_that_is_not_named_is_not_followed", t_a_night_that_is_not_named_is_not_followed},
            {"a_text_that_names_a_night_nobody_follows_is_asked_about", t_a_text_that_names_a_night_nobody_follows_is_asked_about},
            {"the_question_stands_before_a_text_that_is_shown", t_the_question_stands_before_a_text_that_is_shown},
            {"a_hidden_night_has_to_leave_the_list", t_a_hidden_night_has_to_leave_the_list},
            {"a_removed_night_has_to_leave_the_list", t_a_removed_night_has_to_leave_the_list},
            {"a_correction_online_asks_the_same", t_a_correction_online_asks_the_same},
            {"a_named_night_is_watched_after_the_week_is_over", t_a_named_night_is_watched_after_the_week_is_over},
            {"a_list_given_later_starts_from_what_is_true_then", t_a_list_given_later_starts_from_what_is_true_then},
            {"a_sheet_ends_when_a_named_night_moves", t_a_sheet_ends_when_a_named_night_moves},
            {"a_wrong_list_stores_nothing", t_a_wrong_list_stores_nothing},
            {"a_post_of_an_event_takes_no_list", t_a_post_of_an_event_takes_no_list})
