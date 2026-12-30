#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/system/tests/posting_names_story_helpers.h"

static void posting_names_story_each_change_of_a_named_night_holds_the_post(ctest_t *test) {
    for (uint32_t variant = 0; variant < POSTING_NAMES_STORY_CHANGE_COUNT; variant++) {
        posting_names_story_change_case(test, variant);
    }
}

static void posting_names_story_called_off_and_on_again_still_needs_a_new_yes(ctest_t *test) {
    posting_names_story_start_named(test);
    posting_names_kit_plan(test);
    approval_kit_event(test, POSTING_NAMES_FAR, POSTING_NAMES_CANCELLED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    approval_kit_event(test, POSTING_NAMES_FAR, POSTING_NAMES_PUBLISHED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, posting_names_kit_alerts_say(test, "alert kind=approval_lost"));
    posting_names_kit_send(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    posting_names_story_no_hidden(test);
}

static void posting_names_story_a_change_before_the_yes_holds_nothing_after_it(ctest_t *test) {
    posting_names_story_start_named(test);
    approval_kit_event(test, POSTING_NAMES_FAR + 3600, POSTING_NAMES_PUBLISHED);
    CHECK(test, posting_names_kit_approve(test));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    approval_kit_answer(test, POSTING_NAMES_SENT);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK_EQ_U64(test, posting_names_story_count(approval_kit_reply(), "alert kind="), 0);
    posting_names_story_no_hidden(test);
}

static void posting_names_story_the_second_of_two_nights_counts_when_the_first_is_over(ctest_t *test) {
    posting_names_story_two_lists(test);
    CHECK(test, posting_names_kit_compose(test, posting_names_story_two_list));
    posting_names_kit_note_post(test);
    posting_names_kit_plan(test);
    CHECK_EQ_I64(test, posting_bench_tick(approval_kit_bench(), POSTING_NAMES_STORY_SEEK_S), EVSTEP_DONE);
    approval_kit_event_until_of(test, POSTING_NAMES_STORY_SECOND,
                                POSTING_NAMES_FAR + POSTING_NAMES_STORY_SECOND_DAY * POSTING_NAMES_DAY + 3600,
                                POSTING_NAMES_PUBLISHED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, posting_names_kit_alerts_say(test, "alert kind=approval_lost"));
    CHECK(test, approval_kit_says("Late Show: was Wednesday, 17 February 2027 at 12:00, now Wednesday, 17 February 2027 at 13:00"));
    CHECK(test, !approval_kit_says("Winter Show"));
    posting_names_kit_send(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    posting_names_story_no_hidden(test);
}

static void posting_names_story_a_night_that_is_over_does_nothing_any_more(ctest_t *test) {
    posting_names_kit_start_named(test);
    posting_names_kit_witness(test);
    posting_names_kit_send(test);
    CHECK_EQ_I64(test, posting_bench_tick(approval_kit_bench(), POSTING_NAMES_STORY_SEEK_S), EVSTEP_DONE);
    approval_kit_name(test, "Lantern Supper");
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK_EQ_U64(test, posting_names_story_count(approval_kit_reply(), "alert kind="), 0);
    posting_names_story_no_hidden(test);
}

static void posting_names_story_edit_of_the_list_alone_asks_for_a_new_yes(ctest_t *test) {
    static char more[96];
    char old_hash[POSTING_NAMES_HASH_TEXT];
    posting_names_story_start_named(test);
    posting_names_kit_send(test);
    CHECK(test, posting_names_kit_hash(test, old_hash));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets are out\",\"events\":[]"));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_NAMES_SET), 2);
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%s\"", old_hash);
    CHECK(test, !posting_names_kit_tool(test, POSTING_TOOL_APPROVE, more));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("state: draft"));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets are out\",\"events\":[]"));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_NAMES_SET), 2);
    posting_names_story_list_edit_renews_mark(test);
    posting_names_story_no_hidden(test);
}

static void posting_names_story_an_edit_without_a_list_keeps_it(ctest_t *test) {
    posting_names_story_start_named(test);
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets at the door\""));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_NAMES_SET), 1);
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("and also Winter Show on Sunday, 14 February 2027 at 12:00, no others."));
    posting_names_kit_plan(test);
    approval_kit_event(test, POSTING_NAMES_FAR + 3600, POSTING_NAMES_PUBLISHED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, posting_names_kit_alerts_say(test, "Winter Show: was Sunday, 14 February 2027 at 12:00, now Sunday, 14 February 2027 at 13:00"));
    posting_names_story_no_hidden(test);
}

static void posting_names_story_withdrawn_and_written_again_keeps_the_list(ctest_t *test) {
    posting_names_story_start_named(test);
    CHECK(test, posting_names_kit_approve(test));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets at the door\""));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_NAMES_SET), 1);
    posting_names_kit_plan(test);
    approval_kit_event(test, POSTING_NAMES_FAR + 3600, POSTING_NAMES_PUBLISHED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, posting_names_kit_alerts_say(test, "Winter Show: was Sunday, 14 February 2027 at 12:00, now Sunday, 14 February 2027 at 13:00"));
    posting_names_kit_send(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    posting_names_story_no_hidden(test);
}

static void posting_names_story_eight_nights_and_nine(ctest_t *test) {
    const uint32_t drafted_before = approval_kit_count(EDITORIAL_POST_DRAFTED);
    posting_names_story_nine_lists(test);
    CHECK(test, posting_names_kit_compose(test, posting_names_story_eight_list));
    posting_names_kit_note_post(test);
    posting_names_kit_plan(test);
    approval_kit_event_until_of(test, APPROVAL_KIT_EVENT + 7u,
                                POSTING_NAMES_FAR + 7 * POSTING_NAMES_DAY + 3600, POSTING_NAMES_PUBLISHED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, posting_names_kit_alerts_say(test, "alert kind=approval_lost"));
    CHECK(test, approval_kit_says("Night Eight: was Sunday, 21 February 2027 at 12:00, now Sunday, 21 February 2027 at 13:00"));
    CHECK(test, !posting_names_kit_compose_numbered(test, 9u, POSTING_NAMES_WEEK, posting_names_story_nine_list));
    CHECK(test, approval_kit_says("Refused: events must be a list of at most 8 event ids"));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_DRAFTED), drafted_before + 1u);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_NAMES_SET), 1);
    posting_names_story_no_hidden(test);
}

static void posting_names_story_the_33rd_post_with_a_list_is_refused_and_without_one_is_not(ctest_t *test) {
    uint32_t drafted_before;
    posting_names_story_open(test);
    for (uint32_t number = 0; number < POSTING_NAMES_STORY_WATCHED; number++) {
        CHECK(test, posting_names_kit_compose_numbered(test, number, POSTING_NAMES_WEEK, ""));
    }
    drafted_before = approval_kit_count(EDITORIAL_POST_DRAFTED);
    CHECK(test, !posting_names_kit_compose_numbered(test, POSTING_NAMES_STORY_WATCHED, POSTING_NAMES_WEEK,
                                                    posting_names_kit_events()));
    CHECK(test, approval_kit_says("Refused: 32 other hand-written posts are watched already"));
    CHECK(test, approval_kit_says("Nothing was stored. Write the post without `events` (in an edit: `events` as []), or wait until"
                                  " the week and the named events of one of them are over."));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_DRAFTED), drafted_before);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_NAMES_SET), 0);
    CHECK(test, posting_names_kit_compose_numbered(test, POSTING_NAMES_STORY_WATCHED, POSTING_NAMES_WEEK, ""));
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_POST_DRAFTED), drafted_before + 1u);
    posting_names_kit_note_post(test);
    posting_names_story_no_hidden(test);
}

static void posting_names_story_approve_period_holds_and_lets_go_as_approve_does(ctest_t *test) {
    char hash[POSTING_NAMES_HASH_TEXT];
    posting_names_story_start_named(test);
    approval_kit_event(test, POSTING_NAMES_FAR, POSTING_NAMES_HIDDEN);
    CHECK(test, posting_names_kit_hash(test, hash));
    (void)posting_names_kit_approve_period(test, 1, 4102444800, hash);
    CHECK(test, approval_kit_says("approved=0 refused=1"));
    approval_kit_event(test, POSTING_NAMES_FAR, POSTING_NAMES_PUBLISHED);
    CHECK(test, posting_names_kit_hash(test, hash));
    (void)posting_names_kit_approve_period(test, 1, 4102444800, hash);
    CHECK(test, approval_kit_says("approved=1 refused=0"));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_event(test, POSTING_NAMES_FAR + 3600, POSTING_NAMES_PUBLISHED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, posting_names_kit_alerts_say(test, "alert kind=approval_lost"));
    posting_names_kit_send(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    posting_names_story_no_hidden(test);
}

static void posting_names_story_by_hand_the_pack_waits(ctest_t *test) {
    posting_names_story_manual_setup(test);
    posting_names_kit_plan(test);
    approval_kit_event(test, POSTING_NAMES_FAR + 3600, POSTING_NAMES_PUBLISHED);
    approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, manual_open_count(posting_bench_manual(approval_kit_bench())), 0);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, !approval_kit_says("alert kind=manual_pack"));
    CHECK(test, approval_kit_says("alert kind=approval_lost"));
    CHECK(test, posting_names_kit_approve(test));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, manual_open_count(posting_bench_manual(approval_kit_bench())), 1);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, posting_names_kit_alerts_say(test, "alert kind=manual_pack"));
    posting_names_story_no_hidden(test);
}

static void posting_names_story_through_the_desk_nothing_leaves(ctest_t *test) {
    posting_names_story_desk_setup(test);
    posting_names_kit_plan(test);
    approval_kit_event(test, POSTING_NAMES_FAR + 3600, POSTING_NAMES_PUBLISHED);
    approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, desk_jobs_open_count(posting_bench_desk(approval_kit_bench())), 0);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, !approval_kit_says("alert kind=desk_job"));
    CHECK(test, approval_kit_says("alert kind=approval_lost"));
    CHECK(test, posting_names_kit_approve(test));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SCHEDULE, ",\"at\":\"now\""));
    approval_kit_run_to_call(test);
    CHECK_EQ_I64(test, e2e_tick_kind(approval_kit_bench(), ASSIST_CLOCK_TICK, 1u), EVSTEP_DONE);
    CHECK_EQ_U64(test, desk_jobs_open_count(posting_bench_desk(approval_kit_bench())), 1);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, posting_names_kit_alerts_say(test, "alert kind=desk_job"));
    posting_names_story_no_hidden(test);
}

static void posting_names_story_a_restart_in_the_middle_changes_nothing(ctest_t *test) {
    posting_names_story_moved_restarted(test);
    posting_names_story_second_restarted(test);
}

static void posting_names_story_online_and_then_hidden(ctest_t *test) {
    posting_names_story_start_named(test);
    posting_names_kit_send(test);
    approval_kit_event(test, POSTING_NAMES_FAR, POSTING_NAMES_HIDDEN);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK_EQ_U64(test, posting_names_story_count(approval_kit_reply(), "alert kind="), 1);
    CHECK(test, approval_kit_says("kind=week_changed"));
    CHECK(test, approval_kit_says("an event on Sunday, 14 February 2027 at 12:00 is no longer public"));
    posting_names_story_no_name(test, "Winter Show");
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets at the door\",\"events\":[]"));
    CHECK(test, posting_names_kit_approve(test));
    posting_names_story_no_hidden(test);
}

static void posting_names_story_the_longest_answer_of_compose_is_whole(ctest_t *test) {
    static char args[1536];
    static const char name[] = "The Long Night of the Winter Lanterns and Paper Dragons!";
    static const char text[] = "\\t\\t\\t\\t\\t\\t\\t\\t\\t\\t\\r\\n\\r\\n\\r\\n\\r\\n\\r\\n\\r\\n\\r\\n\\r\\n\\r\\n\\r\\n"
                               "15 September 2027, 22 September 2027, 29 September 2027, 13 October 2027, 20 October 2027, "
                               "27 October 2027, 10 November 2027, 17 November 2027, 24 November 2027, 15 December 2027";
    const int64_t wednesday_utc = 1821002400;
    posting_names_kit_open(test);
    approval_kit_name(test, name);
    approval_kit_event(test, wednesday_utc, POSTING_NAMES_CANCELLED);
    (void)snprintf(args, sizeof args, "{\"key\":\"week\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,\"text\":\"%s\"%s}",
                   (long long)POSTING_NAMES_WEEK, text, posting_names_kit_events());
    CHECK(test, approval_kit_tool(test, POSTING_NAMES_COMPOSE, args));
    CHECK(test, approval_kit_says("changed: 10 tabs became spaces, 10 line ends CR LF became line breaks.\n"));
    CHECK(test, approval_kit_says("The post names The Long Night of the Winter Lanterns and Paper Dragons! on Wednesday, 15 September 2027 at "));
    CHECK(test, approval_kit_says(" (cancelled): check that the text says so.\nThe text speaks of Wednesday, 22 September 2027, of "
                                  "Wednesday, 29 September 2027, of Wednesday, 13 October 2027 and of more days. If the calendar has events"
                                  " on those days, name them with `events`, or nobody is told when they change. The text has more dates than"
                                  " are checked here: look at the others yourself, and name their nights with `events`.\n"));
}

CTEST_SUITE("posting_names_story",
            {"each_change_of_a_named_night_holds_the_post",
             posting_names_story_each_change_of_a_named_night_holds_the_post},
            {"called_off_and_on_again_still_needs_a_new_yes",
             posting_names_story_called_off_and_on_again_still_needs_a_new_yes},
            {"a_change_before_the_yes_holds_nothing_after_it",
             posting_names_story_a_change_before_the_yes_holds_nothing_after_it},
            {"the_second_of_two_nights_counts_when_the_first_is_over",
             posting_names_story_the_second_of_two_nights_counts_when_the_first_is_over},
            {"a_night_that_is_over_does_nothing_any_more",
             posting_names_story_a_night_that_is_over_does_nothing_any_more},
            {"edit_of_the_list_alone_asks_for_a_new_yes",
             posting_names_story_edit_of_the_list_alone_asks_for_a_new_yes},
            {"an_edit_without_a_list_keeps_it",
             posting_names_story_an_edit_without_a_list_keeps_it},
            {"withdrawn_and_written_again_keeps_the_list",
             posting_names_story_withdrawn_and_written_again_keeps_the_list},
            {"eight_nights_and_nine", posting_names_story_eight_nights_and_nine},
            {"the_33rd_post_with_a_list_is_refused_and_without_one_is_not",
             posting_names_story_the_33rd_post_with_a_list_is_refused_and_without_one_is_not},
            {"approve_period_holds_and_lets_go_as_approve_does",
             posting_names_story_approve_period_holds_and_lets_go_as_approve_does},
            {"by_hand_the_pack_waits", posting_names_story_by_hand_the_pack_waits},
            {"through_the_desk_nothing_leaves", posting_names_story_through_the_desk_nothing_leaves},
            {"a_restart_in_the_middle_changes_nothing",
             posting_names_story_a_restart_in_the_middle_changes_nothing},
            {"online_and_then_hidden", posting_names_story_online_and_then_hidden},
            {"the_longest_answer_of_compose_is_whole", posting_names_story_the_longest_answer_of_compose_is_whole})
