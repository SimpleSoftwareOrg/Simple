#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/system/tests/posting_names_story_helpers.h"

static const char *posting_names_lock_far_edit(void) {
    static char more[160];
    (void)snprintf(more, sizeof more, ",\"text\":\"Tickets at the door\"%s", posting_names_kit_events());
    return more;
}

static void posting_names_lock_withdraw_and_fill(ctest_t *test) {
    posting_names_story_open(test);
    for (uint32_t number = 0; number < POSTING_NAMES_STORY_WATCHED; number++) {
        CHECK(test, posting_names_kit_compose_numbered(test, number, POSTING_NAMES_WEEK, posting_names_kit_events()));
    }
    posting_names_kit_note_post(test);
    CHECK(test, !posting_names_kit_compose_numbered(test, 40u, POSTING_NAMES_WEEK, posting_names_kit_events()));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, posting_names_kit_compose_numbered(test, 41u, POSTING_NAMES_WEEK, posting_names_kit_events()));
}

static void posting_names_lock_a_withdrawn_post_gives_its_place_and_asks_for_its_list_again(ctest_t *test) {
    posting_names_lock_withdraw_and_fill(test);
    CHECK(test, !posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets at the door\""));
    CHECK(test, approval_kit_says("Refused: this post named nights, and their list was given up"));
    CHECK(test, !posting_names_kit_tool(test, POSTING_TOOL_EDIT, posting_names_lock_far_edit()));
    CHECK(test, approval_kit_says("Refused: 32 other hand-written posts are watched already"));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets at the door\",\"events\":[]"));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets at the bar\""));
    CHECK(test, posting_names_kit_approve(test));
}

static void posting_names_lock_typed_into_the_past_and_corrected_holds(ctest_t *test) {
    static const uint8_t statuses[] = {POSTING_NAMES_PUBLISHED, POSTING_NAMES_HIDDEN};
    for (uint32_t index = 0; index < sizeof statuses; index++) {
        posting_names_story_start_named(test);
        approval_kit_event(test, APPROVAL_KIT_START - 40 * POSTING_NAMES_DAY, statuses[index]);
        posting_names_kit_plan(test);
        approval_kit_event(test, POSTING_NAMES_FAR + 5 * POSTING_NAMES_DAY, POSTING_NAMES_PUBLISHED);
        approval_kit_run_to_call(test);
        CHECK_EQ_U64(test, approval_kit_calls(), 0);
        CHECK(test, posting_names_kit_alerts_say(test, "alert kind=approval_lost"));
    }
}

static void posting_names_lock_moved_later_and_hidden_after_its_old_end_is_refused(ctest_t *test) {
    posting_names_story_start_named(test);
    approval_kit_event(test, POSTING_NAMES_FAR + 20 * POSTING_NAMES_DAY, POSTING_NAMES_PUBLISHED);
    CHECK_EQ_I64(test, posting_bench_tick(approval_kit_bench(), POSTING_NAMES_STORY_SEEK_S), EVSTEP_DONE);
    approval_kit_event(test, POSTING_NAMES_FAR + 20 * POSTING_NAMES_DAY, POSTING_NAMES_HIDDEN);
    CHECK(test, !posting_names_kit_approve(test));
    CHECK(test, approval_kit_says("the post names an event that is not published in the calendar"));
}

static void posting_names_lock_the_new_day_of_a_hidden_night_is_never_told(ctest_t *test) {
    posting_names_story_start_named(test);
    approval_kit_event(test, POSTING_NAMES_FAR + 5 * POSTING_NAMES_DAY, POSTING_NAMES_HIDDEN);
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("and also an event on Sunday, 14 February 2027 at 12:00 that is not published in the calendar, no others."));
    CHECK(test, !approval_kit_says("19 February"));
    CHECK(test, !posting_names_kit_approve(test));
    CHECK(test, !approval_kit_says("19 February"));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets at the door\""));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, !approval_kit_says("19 February") && !approval_kit_says("Winter Show"));
}

static void posting_names_lock_a_cancelled_night_is_called_cancelled(ctest_t *test) {
    posting_names_story_open(test);
    approval_kit_event(test, POSTING_NAMES_FAR, POSTING_NAMES_CANCELLED);
    CHECK(test, posting_names_kit_compose(test, posting_names_kit_events()));
    CHECK(test, approval_kit_says("The post names Winter Show on Sunday, 14 February 2027 at 12:00 (cancelled): check that the text says so."));
    posting_names_kit_note_post(test);
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("and also Winter Show on Sunday, 14 February 2027 at 12:00 (cancelled), no others."));
    posting_names_kit_send(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 1);
}

static void posting_names_lock_over_at_the_yes_and_then_removed_holds(ctest_t *test) {
    posting_names_story_start_named(test);
    approval_kit_event(test, APPROVAL_KIT_START - 40 * POSTING_NAMES_DAY, POSTING_NAMES_PUBLISHED);
    posting_names_kit_plan(test);
    approval_kit_remove_event(test);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, posting_names_kit_alerts_say(test, "alert kind=approval_lost"));
    posting_names_kit_send(test);
}

static void posting_names_lock_over_and_without_a_seat_at_the_yes_holds_when_corrected(ctest_t *test) {
    posting_names_story_start_named(test);
    approval_kit_event(test, APPROVAL_KIT_START - 40 * POSTING_NAMES_DAY, POSTING_NAMES_PUBLISHED);
    for (uint32_t index = 0; index < POSTING_EVENT_BOOK_ROWS; index++) {
        approval_kit_event_until_of(test, 200u + index, APPROVAL_KIT_START + 20 * POSTING_NAMES_DAY + (int64_t)index * 60, POSTING_NAMES_PUBLISHED);
    }
    posting_names_kit_plan(test);
    approval_kit_event(test, APPROVAL_KIT_START + 12 * POSTING_NAMES_DAY, POSTING_NAMES_PUBLISHED);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    CHECK(test, posting_names_kit_alerts_say(test, "alert kind=approval_lost"));
    posting_names_kit_send(test);
}

static void posting_names_lock_outside_the_nearest_is_not_called_gone(ctest_t *test) {
    posting_names_story_start_named(test);
    for (uint32_t index = 0; index < POSTING_EVENT_BOOK_ROWS + 6u; index++) {
        approval_kit_event_until_of(test, 200u + index, APPROVAL_KIT_START + 20 * POSTING_NAMES_DAY + (int64_t)index * 60, POSTING_NAMES_PUBLISHED);
    }
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("an event that has no room here (the 128 nearest are followed)"));
    CHECK(test, !approval_kit_says("no longer in the calendar"));
    CHECK(test, !posting_names_kit_approve(test));
}

CTEST_SUITE("posting_names_lock_story",
            {"a_withdrawn_post_gives_its_place_and_asks_for_its_list_again",
             posting_names_lock_a_withdrawn_post_gives_its_place_and_asks_for_its_list_again},
            {"typed_into_the_past_and_corrected_holds",
             posting_names_lock_typed_into_the_past_and_corrected_holds},
            {"moved_later_and_hidden_after_its_old_end_is_refused",
             posting_names_lock_moved_later_and_hidden_after_its_old_end_is_refused},
            {"the_new_day_of_a_hidden_night_is_never_told",
             posting_names_lock_the_new_day_of_a_hidden_night_is_never_told},
            {"a_cancelled_night_is_called_cancelled",
             posting_names_lock_a_cancelled_night_is_called_cancelled},
            {"over_at_the_yes_and_then_removed_holds",
             posting_names_lock_over_at_the_yes_and_then_removed_holds},
            {"over_and_without_a_seat_at_the_yes_holds_when_corrected",
             posting_names_lock_over_and_without_a_seat_at_the_yes_holds_when_corrected},
            {"outside_the_nearest_is_not_called_gone",
             posting_names_lock_outside_the_nearest_is_not_called_gone})
