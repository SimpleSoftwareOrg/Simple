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
    CHECK(test, approval_kit_says("an event of its week was changed"));
}

static void t_a_moved_event_holds_the_planned_post(ctest_t *test) {
    CHECK(test, walk_play(test, "n5"));
    posting_walk_held_plain_no_new_call(test, 0u);
    posting_walk_held_plain_check_stale(test);
    posting_walk_held_plain_check_week_alert(test);
}

static void t_the_same_text_goes_after_a_new_yes(ctest_t *test) {
    CHECK(test, walk_play(test, "n5a"));
    CHECK(test, walk_act(test, 'p'));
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
    CHECK(test, approval_kit_says("stays online") || approval_kit_says("still online") || approval_kit_says("old text"));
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
            {"the_weekly_message_is_held_like_any_other", t_the_weekly_message_is_held_like_any_other},
            {"a_restart_changes_nothing", t_a_restart_changes_nothing},
            {"the_new_letters_are_refused_for_a_post_with_an_event", t_the_new_letters_are_refused_for_a_post_with_an_event},
            {"a_removed_event_is_not_changed_again", t_a_removed_event_is_not_changed_again},
            {"another_event_comes_once", t_another_event_comes_once},
            {"the_toggles_go_both_ways", t_the_toggles_go_both_ways})
