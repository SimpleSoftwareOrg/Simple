#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_names_story_helpers.h"

enum {
    ROW_PAST = 40 * POSTING_NAMES_DAY,
    ROW_LATER_NOW = POSTING_NAMES_STORY_SEEK_S + 4 * POSTING_NAMES_DAY,
    ROW_LATER = 40 * POSTING_NAMES_DAY,
    ROW_NEXT_EVENT = 60,
    ROW_CROWD_FIRST = 200
};

static const char ROW_EDIT[] = ",\"text\":\"Tickets at the door\"";

static const char *row_list_of(uint32_t number) {
    static char list[96];
    char hex[2 * EDITORIAL_ID_BYTES + 1];
    posting_names_kit_event_hex(number, hex);
    (void)snprintf(list, sizeof list, ",\"events\":[\"%s\"]", hex);
    return list;
}

static void row_crowd(ctest_t *test, uint32_t count, int64_t from) {
    for (uint32_t index = 0; index < count; index++) {
        approval_kit_event_until_of(test, ROW_CROWD_FIRST + index, from + (int64_t)index * 60, POSTING_NAMES_PUBLISHED);
    }
}

static void row_typed_into_the_past(ctest_t *test) {
    approval_kit_event(test, APPROVAL_KIT_START - ROW_PAST, POSTING_NAMES_PUBLISHED);
}

static void row_fill(ctest_t *test, uint32_t count) {
    for (uint32_t number = 0; number < count; number++) {
        CHECK(test, posting_names_kit_compose_numbered(test, 100u + number, POSTING_NAMES_WEEK, row_list_of(POSTING_NAMES_STORY_SECOND)));
    }
}

static void row_ends(ctest_t *test, uint32_t calls) {
    CHECK_EQ_U64(test, approval_kit_calls(), 0);
    approval_kit_run_to_call(test);
    CHECK_EQ_U64(test, approval_kit_calls(), calls);
}

static void row_compose(ctest_t *test) {
    posting_names_story_two_lists(test);
    CHECK(test, posting_names_kit_compose(test, posting_names_kit_events()));
    posting_names_kit_note_post(test);
}

static void row_an_approved_post_keeps_its_row(ctest_t *test) {
    for (uint32_t act = 0; act < 3u; act++) {
        row_compose(test);
        row_typed_into_the_past(test);
        posting_names_kit_plan(test);
        row_fill(test, POSTING_NAMES_STORY_WATCHED - 1u);
        CHECK(test, !posting_names_kit_compose_numbered(test, 99u, POSTING_NAMES_WEEK, row_list_of(POSTING_NAMES_STORY_SECOND)));
        CHECK(test, approval_kit_says("Withdraw only a post that is not out yet"));
        if (act == 1u) approval_kit_remove_event(test);
        if (act == 2u) approval_kit_event(test, APPROVAL_KIT_START + 12 * POSTING_NAMES_DAY, POSTING_NAMES_PUBLISHED);
        row_ends(test, act == 0u ? 1u : 0u);
    }
}

static void row_used_begin(ctest_t *test) {
    posting_names_story_two_lists(test);
    row_fill(test, POSTING_NAMES_STORY_WATCHED);
    CHECK_EQ_I64(test, posting_bench_tick(approval_kit_bench(), ROW_LATER_NOW), EVSTEP_DONE);
    approval_kit_event(test, POSTING_NAMES_FAR + ROW_LATER, POSTING_NAMES_PUBLISHED);
    approval_kit_event_until_of(test, ROW_NEXT_EVENT, POSTING_NAMES_FAR + 12 * POSTING_NAMES_DAY, POSTING_NAMES_PUBLISHED);
    CHECK(test, posting_names_kit_compose_numbered(test, 1u, POSTING_NAMES_FAR + 6 * POSTING_NAMES_DAY, posting_names_kit_events()));
    posting_names_kit_note_post(test);
}

static void row_used_next_post(ctest_t *test) {
    CHECK(test, posting_names_kit_compose_numbered(test, 2u, POSTING_NAMES_FAR + 6 * POSTING_NAMES_DAY, row_list_of(ROW_NEXT_EVENT)));
}

static void row_used_removed(ctest_t *test) {
    for (uint32_t act = 0; act < 3u; act++) {
        row_used_begin(test);
        row_typed_into_the_past(test);
        posting_names_kit_plan(test);
        row_used_next_post(test);
        if (act == 1u) approval_kit_remove_event(test);
        if (act == 2u) approval_kit_remove_event_of(test, POSTING_NAMES_STORY_SECOND);
        row_ends(test, act == 1u ? 0u : 1u);
    }
}

static void row_used_seatless_corrected(ctest_t *test) {
    row_used_begin(test);
    row_typed_into_the_past(test);
    row_crowd(test, 64u, POSTING_NAMES_FAR + 20 * POSTING_NAMES_DAY);
    posting_names_kit_plan(test);
    row_used_next_post(test);
    approval_kit_event(test, POSTING_NAMES_FAR + 11 * POSTING_NAMES_DAY, POSTING_NAMES_PUBLISHED);
    row_ends(test, 0);
}

static void row_used_taken_up_again(ctest_t *test) {
    row_used_begin(test);
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_WITHDRAW, ""));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ROW_EDIT));
    row_used_next_post(test);
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says("Winter Show"));
    CHECK(test, !approval_kit_says("their list was given up"));
}

static void row_seatless_removed(ctest_t *test) {
    for (uint32_t is_after = 0; is_after < 2u; is_after++) {
        posting_names_story_start_named(test);
        row_typed_into_the_past(test);
        if (is_after == 0u) row_crowd(test, 64u, APPROVAL_KIT_START + 20 * POSTING_NAMES_DAY);
        posting_names_kit_plan(test);
        if (is_after != 0u) row_crowd(test, 66u, APPROVAL_KIT_START + 20 * POSTING_NAMES_DAY);
        approval_kit_remove_event(test);
        row_ends(test, 0);
    }
}

static void row_past_cancelled_or_hidden(ctest_t *test) {
    static const uint8_t statuses[] = {POSTING_NAMES_CANCELLED, POSTING_NAMES_HIDDEN};
    for (uint32_t index = 0; index < 2u * sizeof statuses; index++) {
        posting_names_story_start_named(test);
        row_typed_into_the_past(test);
        if (index >= sizeof statuses) row_crowd(test, 64u, APPROVAL_KIT_START + 20 * POSTING_NAMES_DAY);
        posting_names_kit_plan(test);
        approval_kit_event(test, APPROVAL_KIT_START - ROW_PAST, statuses[index % sizeof statuses]);
        row_ends(test, 0);
        CHECK(test, posting_names_kit_alerts_say(test, "alert kind=approval_lost"));
    }
}

static void row_simply_over(ctest_t *test) {
    row_compose(test);
    CHECK_EQ_I64(test, posting_bench_tick(approval_kit_bench(), POSTING_NAMES_STORY_SEEK_S), EVSTEP_DONE);
    row_fill(test, POSTING_NAMES_STORY_WATCHED);
}

static void row_a_draft_without_its_row_goes_out_when_all_is_over(ctest_t *test) {
    for (uint32_t act = 0; act < 3u; act++) {
        row_simply_over(test);
        posting_names_kit_plan(test);
        if (act == 1u) approval_kit_remove_event(test);
        if (act == 2u) approval_kit_event(test, POSTING_NAMES_FAR + 60 * POSTING_NAMES_DAY, POSTING_NAMES_PUBLISHED);
        row_ends(test, act == 0u ? 1u : 0u);
    }
}

static void row_a_draft_without_its_row_asks_again_when_a_night_changed(ctest_t *test) {
    row_simply_over(test);
    approval_kit_event(test, POSTING_NAMES_FAR + 60 * POSTING_NAMES_DAY, POSTING_NAMES_PUBLISHED);
    CHECK(test, !posting_names_kit_approve(test));
    CHECK(test, approval_kit_says("the post names nights, but their list was given up"));
    CHECK(test, !posting_names_kit_tool(test, POSTING_TOOL_EDIT, ROW_EDIT));
    CHECK(test, approval_kit_says("Refused: this post named nights, and their list was given up"));
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ",\"text\":\"Tickets at the door\",\"events\":[]"));
    CHECK(test, posting_names_kit_approve(test));
}

static void row_a_post_online_gives_its_row_and_can_be_corrected(ctest_t *test) {
    row_compose(test);
    posting_names_kit_send(test);
    row_fill(test, 1u);
    CHECK_EQ_I64(test, posting_bench_tick(approval_kit_bench(), POSTING_NAMES_STORY_SEEK_S), EVSTEP_DONE);
    for (uint32_t number = 1u; number < POSTING_NAMES_STORY_WATCHED; number++) {
        CHECK(test, posting_names_kit_compose_numbered(test, 100u + number, POSTING_NAMES_WEEK, row_list_of(POSTING_NAMES_STORY_SECOND)));
    }
    CHECK(test, posting_names_kit_tool(test, POSTING_TOOL_EDIT, ROW_EDIT));
    CHECK(test, posting_names_kit_approve(test));
}

CTEST_SUITE("posting_names_row_story",
            {"an_approved_post_keeps_its_row", row_an_approved_post_keeps_its_row},
            {"used_removed", row_used_removed},
            {"used_seatless_corrected", row_used_seatless_corrected},
            {"used_taken_up_again", row_used_taken_up_again},
            {"seatless_removed", row_seatless_removed},
            {"past_cancelled_or_hidden", row_past_cancelled_or_hidden},
            {"a_draft_without_its_row_goes_out_when_all_is_over",
             row_a_draft_without_its_row_goes_out_when_all_is_over},
            {"a_draft_without_its_row_asks_again_when_a_night_changed", row_a_draft_without_its_row_asks_again_when_a_night_changed},
            {"a_post_online_gives_its_row_and_can_be_corrected", row_a_post_online_gives_its_row_and_can_be_corrected})
