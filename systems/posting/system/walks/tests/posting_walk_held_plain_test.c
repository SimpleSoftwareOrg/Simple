#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

static bool posting_walk_held_plain_line_has(const char *line, size_t length, const char *words) {
    const size_t size = strlen(words);
    if (size > length) return false;
    for (size_t offset = 0u; offset + size <= length; offset++) {
        if (memcmp(line + offset, words, size) == 0) return true;
    }
    return false;
}

static uint32_t posting_walk_held_plain_rows_for_post(const char *reply) {
    char own[WALK_HEX];
    uint32_t count = 0u;
    walk_name_post(own);
    for (const char *line = reply; line != NULL && *line != '\0';) {
        const size_t length = strcspn(line, "\n");
        if (strncmp(line, "alert ", 6u) == 0 && posting_walk_held_plain_line_has(line, length, own)) count += 1u;
        line += length + (line[length] == '\n' ? 1u : 0u);
    }
    return count;
}

static void posting_walk_held_plain_no_new_call(ctest_t *test, uint32_t before) {
    walk_run();
    walk_pass(1000u);
    walk_run();
    CHECK_EQ_U64(test, approval_kit_calls(), (uint64_t)before);
    CHECK_EQ_U64(test, walk_now()->call.is_open, 0u);
}

static void posting_walk_held_plain_check_stale(ctest_t *test) {
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("\nstate: stale\n"));
}

static void posting_walk_held_plain_check_week_alert(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK_EQ_U64(test, posting_walk_held_plain_rows_for_post(approval_kit_reply()), 1u);
    CHECK(test, approval_kit_says("an event that it follows was changed"));
}

static void posting_walk_held_plain_check_held_change(ctest_t *test, const char *reason) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK_EQ_U64(test, posting_walk_held_plain_rows_for_post(approval_kit_reply()), 1u);
    CHECK(test, approval_kit_says(reason));
    CHECK(test, approval_kit_says("do=the new text waits for a new yes: look at it with show; if it is right, approve it again"));
}

static void t_a_moved_event_holds_the_planned_post(ctest_t *test) {
    CHECK(test, walk_play(test, "n5"));
    posting_walk_held_plain_no_new_call(test, 0u);
    posting_walk_held_plain_check_stale(test);
    posting_walk_held_plain_check_week_alert(test);
}

static void t_the_same_text_goes_after_a_new_yes(ctest_t *test) {
    CHECK(test, walk_play(test, "n5"));
    CHECK(test, !walk_act(test, 'a'));
    walk_run();
    CHECK_EQ_U64(test, approval_kit_calls(), 0u);
    CHECK(test, walk_act(test, 'a') && walk_act(test, 'p'));
    walk_run();
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
}

static void t_a_change_in_the_last_second_still_holds(ctest_t *test) {
    int64_t planned;
    int64_t now;
    CHECK(test, walk_play(test, "Q"));
    planned = walk_goes_out_at();
    now = walk_clock();
    CHECK(test, planned > now + 3);
    walk_pass(posting_kit_seconds(planned - now - 3));
    CHECK_EQ_I64(test, walk_clock(), planned - 1);
    CHECK(test, walk_act(test, '5'));
    posting_walk_held_plain_no_new_call(test, 0u);
}

static void t_a_new_event_in_the_week_holds_nothing(ctest_t *test) {
    CHECK(test, walk_play(test, "n0"));
    walk_run();
    CHECK(test, walk_now()->call.is_open != 0);
    CHECK_EQ_U64(test, walk_now()->call.method, WALK_SEND);
    CHECK_EQ_U64(test, approval_kit_calls(), 1u);
}

static void t_moved_and_moved_back_still_needs_a_yes(ctest_t *test) {
    CHECK(test, walk_play(test, "n5"));
    approval_kit_event_until_of(test, APPROVAL_KIT_EVENT + 5, APPROVAL_KIT_START + 2 * 86400, WALK_PUBLISHED);
    posting_walk_held_plain_no_new_call(test, 0u);
    posting_walk_held_plain_check_stale(test);
    posting_walk_held_plain_check_week_alert(test);
}

static void t_a_correction_is_held_and_the_old_text_stays(ctest_t *test) {
    CHECK(test, walk_play(test, "nlea"));
    CHECK(test, walk_act(test, '5'));
    posting_walk_held_plain_no_new_call(test, 1u);
    CHECK_EQ_U64(test, walk_online(), 1u);
    CHECK(test, walk_now()->messages[0].text != walk_now()->approved_text);
    CHECK(test, walk_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("The text below is not online. It waits for a new yes") && !approval_kit_says("Nothing has to be done"));
    posting_walk_held_plain_check_held_change(test, "now Sunday, 17 January 2027 at 13:00; the old text is still online, the new one is not");
}

static void t_a_held_correction_is_said_also_when_the_event_is_back(ctest_t *test) {
    CHECK(test, walk_play(test, "nl"));
    CHECK(test, walk_act(test, '7') && walk_act(test, 'e') && walk_act(test, 'a'));
    CHECK(test, walk_act(test, '7'));
    posting_walk_held_plain_no_new_call(test, 1u);
    posting_walk_held_plain_check_held_change(test, "reason=an event that it follows was changed; the old text is still online, the new one is not");
    CHECK(test, walk_act(test, 'a'));
    walk_run();
    CHECK_EQ_U64(test, walk_now()->call.method, WALK_EDIT);
    CHECK(test, walk_act(test, 'l'));
    walk_run();
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, !approval_kit_says("kind=week_changed"));
}

static void posting_walk_held_plain_event_runs(ctest_t *test, const char *story) {
    CHECK(test, walk_play(test, story));
    walk_pass(posting_kit_seconds(walk_now()->week_start_utc + 60 - walk_clock()));
}

static void t_a_running_event_is_still_named(ctest_t *test) {
    posting_walk_held_plain_event_runs(test, "ns");
    CHECK(test, walk_act(test, '7'));
    walk_pass(5u);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("Winter Show: was Sunday, 17 January 2027 at 12:00, now cancelled"));
    posting_walk_held_plain_event_runs(test, "nl");
    CHECK(test, walk_act(test, '7'));
    walk_pass(5u);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("now cancelled") && !approval_kit_says("reason= "));
}

static void t_an_old_view_is_refused_when_a_running_event_changed(ctest_t *test) {
    posting_walk_held_plain_event_runs(test, "nV");
    CHECK(test, walk_act(test, 'v'));
    CHECK(test, walk_act(test, '7'));
    CHECK(test, !walk_act(test, 'b'));
    CHECK(test, walk_act(test, 'a'));
}

static void t_a_correction_that_lost_its_yes_by_a_rule_names_no_event(ctest_t *test) {
    CHECK(test, walk_play(test, "nleaq"));
    walk_pass(5u);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("reason=the yes for its new text has ended; the old text is still online, the new one is not"));
    CHECK(test, !approval_kit_says("an event that it follows") && !approval_kit_says("approve it again"));
}

static void posting_walk_held_plain_hours_pass(ctest_t *test) {
    enum { ROUNDS = 44, SHORT_ROUNDS = 14 };
    for (uint32_t round = 0u; round < ROUNDS; round++) {
        if (walk_now()->call.is_open != 0u) CHECK(test, walk_act(test, 'l'));
        walk_pass(round < SHORT_ROUNDS ? 5u : 300u);
    }
}

static void t_hours_after_a_new_event_the_row_does_not_say_that_a_yes_ended(ctest_t *test) {
    static const char *const STORIES[] = {"4nT", "QB~", "nweaT"};
    for (size_t index = 0u; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        approval_kit_other_brand_event(test, APPROVAL_KIT_START + 7200, 1u);
        posting_walk_held_plain_hours_pass(test);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
        CHECK(test, approval_kit_says("an event that it follows was changed"));
        CHECK(test, !approval_kit_says("the yes for its new text has ended"));
    }
}

static void t_a_text_that_approve_refuses_is_to_be_edited(ctest_t *test) {
    static const char *const STORIES[] = {"nleaq7", "nlea<7"};
    for (size_t index = 0u; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        walk_pass(5u);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
        CHECK(test, approval_kit_says("do=it needs a new yes, but `approve` refuses its text now, and show says why: call edit, then approve"));
        CHECK(test, !approval_kit_says("approve it again"));
    }
}

static void t_a_text_with_a_new_banned_word_is_never_to_be_approved_again(ctest_t *test) {
    static const char *const STORIES[] = {"nq7", "n7q"};
    for (size_t index = 0u; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        walk_pass(5u);
        CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
        CHECK(test, approval_kit_says("do=change the text with edit, then approve it") && !approval_kit_says("approve it again"));
    }
}

static void t_the_weekly_message_is_held_like_any_other(ctest_t *test) {
    CHECK(test, walk_play(test, "Q5B"));
    posting_walk_held_plain_no_new_call(test, 0u);
    posting_walk_held_plain_check_stale(test);
    posting_walk_held_plain_check_week_alert(test);
}

static void t_a_restart_changes_nothing(ctest_t *test) {
    CHECK(test, walk_play(test, "n5S"));
    posting_walk_held_plain_no_new_call(test, 0u);
    posting_walk_held_plain_check_stale(test);
    posting_walk_held_plain_check_week_alert(test);
}

static void t_the_new_letters_are_refused_for_a_post_with_an_event(ctest_t *test) {
    static const char LETTERS[] = "567890";
    CHECK(test, walk_play(test, ""));
    for (const char *letter = LETTERS; *letter != '\0'; letter++) CHECK(test, !walk_act(test, *letter));
}

static void t_a_removed_event_is_not_changed_again(ctest_t *test) {
    static const char LETTERS[] = "56789";
    CHECK(test, walk_play(test, "n9"));
    for (const char *letter = LETTERS; *letter != '\0'; letter++) CHECK(test, !walk_act(test, *letter));
    CHECK(test, walk_act(test, '0'));
}

static void t_another_event_comes_once(ctest_t *test) {
    CHECK(test, walk_play(test, "n0"));
    CHECK(test, !walk_act(test, '0'));
    CHECK(test, walk_act(test, '5'));
}

static bool posting_walk_held_plain_event_name_is(const char *words, uint32_t number) {
    const posting_content_state *content = posting_bench_content(approval_kit_bench());
    uint8_t event_id[EDITORIAL_ID_BYTES];
    const size_t length = strlen(words);
    posting_bench_id(event_id, 0x20u, number);
    for (uint32_t slot = 0u; slot < POSTING_CONTENT_EVENTS_CAP; slot++) {
        const posting_content_event *event = &content->events[slot];
        if (event->used == 0u || memcmp(event->event_id, event_id, EDITORIAL_ID_BYTES) != 0) continue;
        return event->name_len == length && memcmp(event->name, words, length) == 0;
    }
    return false;
}

static void t_the_toggles_go_both_ways(ctest_t *test) {
    CHECK(test, walk_play(test, "n77"));
    CHECK(test, walk_play(test, "n88"));
    CHECK(test, walk_play(test, "n6"));
    CHECK(test, posting_walk_held_plain_event_name_is("Winter Show 1", APPROVAL_KIT_EVENT + 5));
    CHECK(test, walk_act(test, '6'));
    CHECK(test, posting_walk_held_plain_event_name_is("Winter Show 2", APPROVAL_KIT_EVENT + 5));
}

CTEST_SUITE("posting_walk_held_plain",
            {"a_moved_event_holds_the_planned_post", t_a_moved_event_holds_the_planned_post},
            {"the_same_text_goes_after_a_new_yes", t_the_same_text_goes_after_a_new_yes},
            {"a_change_in_the_last_second_still_holds", t_a_change_in_the_last_second_still_holds},
            {"a_new_event_in_the_week_holds_nothing", t_a_new_event_in_the_week_holds_nothing},
            {"moved_and_moved_back_still_needs_a_yes", t_moved_and_moved_back_still_needs_a_yes},
            {"a_correction_is_held_and_the_old_text_stays", t_a_correction_is_held_and_the_old_text_stays},
            {"a_held_correction_is_said_also_when_the_event_is_back", t_a_held_correction_is_said_also_when_the_event_is_back},
            {"a_running_event_is_still_named", t_a_running_event_is_still_named},
            {"an_old_view_is_refused_when_a_running_event_changed", t_an_old_view_is_refused_when_a_running_event_changed},
            {"a_correction_that_lost_its_yes_by_a_rule_names_no_event", t_a_correction_that_lost_its_yes_by_a_rule_names_no_event},
            {"hours_after_a_new_event_the_row_does_not_say_that_a_yes_ended", t_hours_after_a_new_event_the_row_does_not_say_that_a_yes_ended},
            {"a_text_that_approve_refuses_is_to_be_edited", t_a_text_that_approve_refuses_is_to_be_edited},
            {"a_text_with_a_new_banned_word_is_never_to_be_approved_again", t_a_text_with_a_new_banned_word_is_never_to_be_approved_again},
            {"the_weekly_message_is_held_like_any_other", t_the_weekly_message_is_held_like_any_other},
            {"a_restart_changes_nothing", t_a_restart_changes_nothing},
            {"the_new_letters_are_refused_for_a_post_with_an_event", t_the_new_letters_are_refused_for_a_post_with_an_event},
            {"a_removed_event_is_not_changed_again", t_a_removed_event_is_not_changed_again},
            {"another_event_comes_once", t_another_event_comes_once},
            {"the_toggles_go_both_ways", t_the_toggles_go_both_ways})
