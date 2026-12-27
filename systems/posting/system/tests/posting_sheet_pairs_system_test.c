#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/posting/system/tests/posting_sheet_rows.h"
#include "systems/posting/system/tests/posting_sheet_states.h"

enum { PAIRS_APPROVES_ANOTHER = 1, PAIRS_SENDS = 2 };

typedef struct pairs_step {
    const char *what;
    uint8_t needs;
    uint8_t blocks;
    uint8_t blocks_batch;
    uint8_t reserved[5];
} pairs_step;

static const pairs_step PAIRS_STEPS[] = {
    {.what = "quiet days"},
    {.what = "another draft"},
    {.what = "another post approved", .needs = PAIRS_APPROVES_ANOTHER, .blocks = PAIRS_APPROVES_ANOTHER},
    {.what = "another post lost its approval", .needs = PAIRS_APPROVES_ANOTHER, .blocks = PAIRS_APPROVES_ANOTHER},
    {.what = "hour of the week rule"},
    {.what = "time zone"},
    {.what = "own time of the event"},
    {.what = "week batch"},
    {.what = "channel switched off", .blocks = PAIRS_SENDS},
    {.what = "publishing switched off", .blocks = PAIRS_SENDS},
    {.what = "channel stopped", .needs = PAIRS_SENDS},
    {.what = "name of the channel", .blocks = PAIRS_APPROVES_ANOTHER},
    {.what = "the week's batch has left", .needs = PAIRS_APPROVES_ANOTHER, .blocks = PAIRS_APPROVES_ANOTHER | PAIRS_SENDS},
    {.what = "four days later", .blocks_batch = PAIRS_SENDS},
    {.what = "planning window"},
    {.what = "no place at all", .blocks = PAIRS_SENDS},
};

enum { PAIRS_COUNT = sizeof PAIRS_STEPS / sizeof PAIRS_STEPS[0], PAIRS_NAME = 128, PAIRS_AT_ONCE = 2 };

static const sheet_rows_row *pairs_row(ctest_t *test, const char *what) {
    for (size_t index = 0; index < SHEET_ROWS_COUNT; index++) {
        if (strcmp(SHEET_ROWS_TABLE[index].what, what) == 0) return &SHEET_ROWS_TABLE[index];
    }
    CHECK_EQ_STR(test, "", what);
    return &SHEET_ROWS_TABLE[0];
}

static void pairs_play(ctest_t *test, const sheet_rows_row *const rows[2], uint16_t state, uint32_t before) {
    char name[PAIRS_NAME];
    sheet_states_given given;
    (void)snprintf(name, sizeof name, "%s, %s%s", rows[0]->what, before == 0 ? "" : "shown, ", rows[1]->what);
    for (uint32_t in_period = 0; in_period < 2u; in_period++) {
        sheet_states_open(test, state);
        if (before != 0) rows[0]->make(test);
        sheet_states_show(test);
        if (before == 0) rows[0]->make(test);
        rows[1]->make(test);
        given = sheet_states_give(test, in_period != 0);
        CHECK_EQ_STR(test, given.is_taken && !given.reads_same ? name : "", "");
    }
}

static bool pairs_can(const pairs_step *first, const pairs_step *second, uint16_t state) {
    const uint32_t blocked = state == SHEET_ROWS_SELF ? (uint32_t)first->blocks | first->blocks_batch : first->blocks;
    return first != second && (blocked & second->needs) == 0;
}

static void pairs_of(ctest_t *test, uint32_t from, uint16_t state) {
    for (uint32_t first = from; first < from + PAIRS_AT_ONCE; first++) {
        for (uint32_t second = 0; second < PAIRS_COUNT; second++) {
            const sheet_rows_row *rows[2] = {pairs_row(test, PAIRS_STEPS[first].what), pairs_row(test, PAIRS_STEPS[second].what)};
            if (!pairs_can(&PAIRS_STEPS[first], &PAIRS_STEPS[second], state)) continue;
            pairs_play(test, rows, state, 0);
            pairs_play(test, rows, state, 1);
        }
    }
}

static void t_pairs_new_quiet_days_and_another_draft(ctest_t *test) {
    pairs_of(test, 0, SHEET_ROWS_NEW);
}

static void t_pairs_new_another_post_approved_or_lost(ctest_t *test) {
    pairs_of(test, 2, SHEET_ROWS_NEW);
}

static void t_pairs_new_the_hour_or_the_time_zone(ctest_t *test) {
    pairs_of(test, 4, SHEET_ROWS_NEW);
}

static void t_pairs_new_an_own_time_or_the_week_batch(ctest_t *test) {
    pairs_of(test, 6, SHEET_ROWS_NEW);
}

static void t_pairs_new_the_channel_or_publishing_off(ctest_t *test) {
    pairs_of(test, 8, SHEET_ROWS_NEW);
}

static void t_pairs_new_a_stop_or_a_new_name(ctest_t *test) {
    pairs_of(test, 10, SHEET_ROWS_NEW);
}

static void t_pairs_new_the_batch_has_left_or_days_later(ctest_t *test) {
    pairs_of(test, 12, SHEET_ROWS_NEW);
}

static void t_pairs_new_the_window_or_no_place(ctest_t *test) {
    pairs_of(test, 14, SHEET_ROWS_NEW);
}

static void t_pairs_by_itself_quiet_days_and_another_draft(ctest_t *test) {
    pairs_of(test, 0, SHEET_ROWS_SELF);
}

static void t_pairs_by_itself_another_post_approved_or_lost(ctest_t *test) {
    pairs_of(test, 2, SHEET_ROWS_SELF);
}

static void t_pairs_by_itself_the_hour_or_the_time_zone(ctest_t *test) {
    pairs_of(test, 4, SHEET_ROWS_SELF);
}

static void t_pairs_by_itself_an_own_time_or_the_week_batch(ctest_t *test) {
    pairs_of(test, 6, SHEET_ROWS_SELF);
}

static void t_pairs_by_itself_the_channel_or_publishing_off(ctest_t *test) {
    pairs_of(test, 8, SHEET_ROWS_SELF);
}

static void t_pairs_by_itself_a_stop_or_a_new_name(ctest_t *test) {
    pairs_of(test, 10, SHEET_ROWS_SELF);
}

static void t_pairs_by_itself_the_batch_has_left_or_days_later(ctest_t *test) {
    pairs_of(test, 12, SHEET_ROWS_SELF);
}

static void t_pairs_by_itself_the_window_or_no_place(ctest_t *test) {
    pairs_of(test, 14, SHEET_ROWS_SELF);
}

static void t_pairs_again_by_itself_quiet_days_and_another_draft(ctest_t *test) {
    pairs_of(test, 0, SHEET_ROWS_AGAIN_SELF);
}

static void t_pairs_again_by_itself_another_post_approved_or_lost(ctest_t *test) {
    pairs_of(test, 2, SHEET_ROWS_AGAIN_SELF);
}

static void t_pairs_again_by_itself_the_hour_or_the_time_zone(ctest_t *test) {
    pairs_of(test, 4, SHEET_ROWS_AGAIN_SELF);
}

static void t_pairs_again_by_itself_an_own_time_or_the_week_batch(ctest_t *test) {
    pairs_of(test, 6, SHEET_ROWS_AGAIN_SELF);
}

static void t_pairs_again_by_itself_the_channel_or_publishing_off(ctest_t *test) {
    pairs_of(test, 8, SHEET_ROWS_AGAIN_SELF);
}

static void t_pairs_again_by_itself_a_stop_or_a_new_name(ctest_t *test) {
    pairs_of(test, 10, SHEET_ROWS_AGAIN_SELF);
}

static void t_pairs_again_by_itself_the_batch_has_left_or_days_later(ctest_t *test) {
    pairs_of(test, 12, SHEET_ROWS_AGAIN_SELF);
}

static void t_pairs_again_by_itself_the_window_or_no_place(ctest_t *test) {
    pairs_of(test, 14, SHEET_ROWS_AGAIN_SELF);
}

CTEST_SUITE("posting_sheet_pairs_system",
            {"new_quiet_days_and_another_draft", t_pairs_new_quiet_days_and_another_draft},
            {"new_another_post_approved_or_lost", t_pairs_new_another_post_approved_or_lost},
            {"new_the_hour_or_the_time_zone", t_pairs_new_the_hour_or_the_time_zone},
            {"new_an_own_time_or_the_week_batch", t_pairs_new_an_own_time_or_the_week_batch},
            {"new_the_channel_or_publishing_off", t_pairs_new_the_channel_or_publishing_off},
            {"new_a_stop_or_a_new_name", t_pairs_new_a_stop_or_a_new_name},
            {"new_the_batch_has_left_or_days_later", t_pairs_new_the_batch_has_left_or_days_later},
            {"new_the_window_or_no_place", t_pairs_new_the_window_or_no_place},
            {"by_itself_quiet_days_and_another_draft", t_pairs_by_itself_quiet_days_and_another_draft},
            {"by_itself_another_post_approved_or_lost", t_pairs_by_itself_another_post_approved_or_lost},
            {"by_itself_the_hour_or_the_time_zone", t_pairs_by_itself_the_hour_or_the_time_zone},
            {"by_itself_an_own_time_or_the_week_batch", t_pairs_by_itself_an_own_time_or_the_week_batch},
            {"by_itself_the_channel_or_publishing_off", t_pairs_by_itself_the_channel_or_publishing_off},
            {"by_itself_a_stop_or_a_new_name", t_pairs_by_itself_a_stop_or_a_new_name},
            {"by_itself_the_batch_has_left_or_days_later", t_pairs_by_itself_the_batch_has_left_or_days_later},
            {"by_itself_the_window_or_no_place", t_pairs_by_itself_the_window_or_no_place},
            {"again_by_itself_quiet_days_and_another_draft", t_pairs_again_by_itself_quiet_days_and_another_draft},
            {"again_by_itself_another_post_approved_or_lost", t_pairs_again_by_itself_another_post_approved_or_lost},
            {"again_by_itself_the_hour_or_the_time_zone", t_pairs_again_by_itself_the_hour_or_the_time_zone},
            {"again_by_itself_an_own_time_or_the_week_batch", t_pairs_again_by_itself_an_own_time_or_the_week_batch},
            {"again_by_itself_the_channel_or_publishing_off", t_pairs_again_by_itself_the_channel_or_publishing_off},
            {"again_by_itself_a_stop_or_a_new_name", t_pairs_again_by_itself_a_stop_or_a_new_name},
            {"again_by_itself_the_batch_has_left_or_days_later", t_pairs_again_by_itself_the_batch_has_left_or_days_later},
            {"again_by_itself_the_window_or_no_place", t_pairs_again_by_itself_the_window_or_no_place})
