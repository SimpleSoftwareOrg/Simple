#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/shifts/src/shifts_glue.h"
#include "systems/venue/staff/shifts/tests/shifts_bench.h"

enum { TIMES_MANY = 4000, TIMES_TWICE = 1200, TIMES_HOURS = 6, TIMES_STAFFED = 7 };

_Static_assert(TIMES_TWICE > 2 * SHIFTS_TIMES_CAP, "both runs fill the table more than twice");

static const int64_t times_begin = 1700000000;
static shifts_roster times_first;
static shifts_roster times_second;

static void times_fold(shifts_roster *roster, uint16_t kind, const void *payload, int64_t now_utc) {
    const ev_selector *selector = &shifts_module.selectors[0];
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *row = &selector->folds[index];
        const ev_head head = {.len = row->least, .kind = kind, .seq = 1, .time_us = shifts_bench_seconds(now_utc)};
        if (row->kind == kind) row->fold(roster, &head, payload);
    }
}

static int64_t times_start(uint32_t number) {
    return times_begin + (int64_t)number * BENCH_DAY;
}

static calendar_event_set times_event(uint32_t number, int64_t start_utc) {
    calendar_event_set event = {.start_utc = start_utc, .end_utc = start_utc + TIMES_HOURS * BENCH_HOUR, .brand = 1, .status = 1, .kind = 1};
    shifts_bench_id(event.event_id, number);
    return event;
}

static void times_set(shifts_roster *roster, uint32_t number, int64_t start_utc, int64_t now_utc) {
    const calendar_event_set event = times_event(number, start_utc);
    times_fold(roster, SHIFTS_SLOT_EVENT_SET, &event, now_utc);
}

static void times_remove(shifts_roster *roster, uint32_t number) {
    calendar_drop_event event;
    shifts_bench_id(event.event_id, number);
    times_fold(roster, SHIFTS_SLOT_EVENT_REMOVED, &event, times_begin);
}

static void times_row(shifts_roster *roster, uint32_t number) {
    const staff_shift_row row = bench_row_fact(number, (shifts_place){BENCH_BARMAN, 1}, 0, BENCH_ALEX);
    times_fold(roster, STAFF_SHIFTS_ROW_SET, &row, times_begin);
}

static uint8_t times_last(const shifts_roster *roster, uint32_t number, int64_t *start_utc) {
    uint8_t identity[STAFF_ID_BYTES];
    venue_calendar_span span;
    shifts_bench_id(identity, number);
    uint8_t known = shifts_last_times(roster, identity, &span);
    *start_utc = span.from_utc;
    return known;
}

static bool times_known(const shifts_roster *roster, uint32_t number, int64_t start_utc) {
    int64_t found = 0;
    return times_last(roster, number, &found) == SHIFTS_NIGHT_KNOWN && found == start_utc;
}

static bool times_is(const shifts_roster *roster, uint32_t number, uint8_t known) {
    int64_t found = 0;
    return times_last(roster, number, &found) == known && found == 0;
}

static uint32_t times_held(const shifts_roster *roster) {
    uint32_t held = 0;
    for (uint32_t index = 0; index < SHIFTS_TIMES_CAP; index++) held += roster->time[index].state != SHIFTS_TIME_FREE;
    return held;
}

static shifts_roster *times_new(shifts_roster *roster) {
    memset(roster, 0, sizeof *roster);
    return roster;
}

static void t_an_event_removed_before_its_start_leaves_its_times_with_its_shift(ctest_t *test) {
    shifts_roster *roster = times_new(&times_first);
    times_set(roster, 1, times_start(1), times_begin);
    times_row(roster, 1);
    CHECK(test, times_known(roster, 1, times_start(1)));
    times_remove(roster, 1);
    CHECK(test, times_known(roster, 1, times_start(1)) && roster->event[0].n_rows == 1);
    times_remove(roster, 1);
    CHECK(test, times_known(roster, 1, times_start(1)));
    staff_row_drop dropped = {.position = BENCH_BARMAN, .slot = 1};
    shifts_bench_id(dropped.event, 1);
    times_fold(roster, STAFF_SHIFTS_ROW_DROPPED, &dropped, times_begin);
    CHECK(test, times_is(roster, 1, SHIFTS_NIGHT_UNKNOWN) && times_held(roster) == 0);
}

static void t_an_event_removed_after_the_freeze_or_without_a_shift_holds_no_place(ctest_t *test) {
    shifts_roster *roster = times_new(&times_first);
    staff_frozen frozen = {.start_utc = times_start(1), .end_utc = times_start(1) + BENCH_HOUR};
    shifts_bench_id(frozen.event, 1);
    times_set(roster, 1, times_start(1), times_begin);
    times_set(roster, 2, times_start(2), times_begin);
    times_row(roster, 1);
    times_fold(roster, STAFF_SHIFTS_EVENT_FROZEN, &frozen, times_begin);
    times_remove(roster, 1);
    times_remove(roster, 2);
    CHECK_EQ_U64(test, times_held(roster), 0);
    CHECK(test, roster->event[0].state == SHIFTS_ENTRY_FROZEN && roster->event[0].start_utc == times_start(1));
}

static void t_an_event_that_was_moved_and_then_removed_keeps_the_last_times(ctest_t *test) {
    shifts_roster *roster = times_new(&times_first);
    times_row(roster, 1);
    times_set(roster, 1, times_start(1), times_begin);
    times_set(roster, 1, times_start(9), times_begin);
    times_remove(roster, 1);
    CHECK(test, times_known(roster, 1, times_start(9)) && times_held(roster) == 1);
}

static void t_an_event_that_returns_is_as_if_it_never_went(ctest_t *test) {
    shifts_roster *gone = times_new(&times_first);
    shifts_roster *kept = times_new(&times_second);
    times_set(gone, 1, times_start(1), times_begin);
    times_row(gone, 1);
    times_remove(gone, 1);
    times_set(gone, 1, times_start(3), times_begin);
    times_set(kept, 1, times_start(3), times_begin);
    times_row(kept, 1);
    CHECK_EQ_MEM(test, gone, sizeof *gone, kept, sizeof *kept);
}

static void t_the_table_is_full_with_512_events_that_are_not_over(ctest_t *test) {
    shifts_roster *roster = times_new(&times_first);
    for (uint32_t number = 1; number <= SHIFTS_TIMES_CAP + 1; number++) times_set(roster, number, times_start(number), times_begin);
    times_row(roster, SHIFTS_TIMES_CAP + 1);
    times_remove(roster, SHIFTS_TIMES_CAP + 1);
    CHECK_EQ_U64(test, times_held(roster), SHIFTS_TIMES_CAP);
    CHECK(test, times_known(roster, 1, times_start(1)) && times_known(roster, SHIFTS_TIMES_CAP, times_start(SHIFTS_TIMES_CAP)));
    CHECK(test, times_is(roster, SHIFTS_TIMES_CAP + 1, SHIFTS_NIGHT_UNKNOWN));
    CHECK(test, roster->n_events == 1 && roster->event[0].row[0].person == BENCH_ALEX);
    CHECK(test, roster->n_unapplied == 0 && roster->n_rejected == 0);
}

static shifts_roster *times_full(void) {
    shifts_roster *roster = times_new(&times_first);
    for (uint32_t number = 1; number <= SHIFTS_TIMES_CAP; number++) times_set(roster, number, times_start(number), times_begin);
    times_row(roster, 1);
    return roster;
}

static void t_a_full_table_lets_the_oldest_night_that_is_over_go(ctest_t *test) {
    shifts_roster *roster = times_full();
    int64_t now_utc = times_start(4);
    times_set(roster, 601, times_start(601), now_utc);
    CHECK(test, times_known(roster, 601, times_start(601)) && times_known(roster, 1, times_start(1)));
    CHECK(test, times_is(roster, 2, SHIFTS_NIGHT_UNKNOWN) && times_known(roster, 3, times_start(3)));
    times_set(roster, 602, times_start(602), now_utc);
    CHECK(test, times_is(roster, 3, SHIFTS_NIGHT_UNKNOWN) && times_known(roster, 1, times_start(1)));
    times_set(roster, 603, times_start(603), now_utc);
    CHECK(test, times_is(roster, 1, SHIFTS_NIGHT_OVER) && times_known(roster, 4, times_start(4)));
    times_set(roster, 1, times_start(700), times_start(7));
    CHECK(test, times_known(roster, 1, times_start(700)));
}

static void t_a_full_table_takes_no_event_that_is_over_or_of_no_known_time(ctest_t *test) {
    shifts_roster *roster = times_full();
    const calendar_event_set event = times_event(604, times_start(604));
    const ev_head timeless = {.len = sizeof event, .seq = 1, .time_us = INT64_MIN};
    times_row(roster, 605);
    times_set(roster, 605, times_start(2), times_start(4));
    CHECK(test, times_is(roster, 605, SHIFTS_NIGHT_OVER) && times_known(roster, 2, times_start(2)));
    shifts_roster_on_event_set(roster, &timeless, &event);
    CHECK(test, times_is(roster, 604, SHIFTS_NIGHT_UNKNOWN) && times_known(roster, 2, times_start(2)));
}

static void t_a_night_is_over_at_the_very_second_of_its_end(ctest_t *test) {
    shifts_roster *roster = times_full();
    int64_t second_end = times_start(2) + TIMES_HOURS * BENCH_HOUR;
    times_set(roster, 601, times_start(601), second_end - 1);
    CHECK(test, times_known(roster, 601, times_start(601)) && times_is(roster, 1, SHIFTS_NIGHT_OVER));
    times_set(roster, 602, times_start(602), second_end - 1);
    CHECK(test, times_is(roster, 602, SHIFTS_NIGHT_UNKNOWN) && times_known(roster, 2, times_start(2)));
    times_set(roster, 602, times_start(602), second_end);
    CHECK(test, times_known(roster, 602, times_start(602)) && times_is(roster, 2, SHIFTS_NIGHT_UNKNOWN));
}

static void t_an_event_that_ends_at_the_second_of_its_record_takes_no_place(ctest_t *test) {
    shifts_roster *roster = times_full();
    times_row(roster, 605);
    times_set(roster, 605, times_start(2), times_start(2) + TIMES_HOURS * BENCH_HOUR);
    CHECK(test, times_is(roster, 605, SHIFTS_NIGHT_OVER) && times_known(roster, 2, times_start(2)));
}

static bool times_live(shifts_roster *roster, uint32_t events) {
    bool every = true;
    for (uint32_t number = 1; number <= events; number++) {
        int64_t now_utc = times_start(number);
        times_set(roster, number + 1, times_start(number + 1), now_utc);
        every = every && times_known(roster, number + 1, times_start(number + 1));
        if (number % TIMES_STAFFED != 0) continue;
        times_row(roster, number + 1);
        times_remove(roster, number + 1);
        every = every && times_known(roster, number + 1, times_start(number + 1));
    }
    return every;
}

static void t_thousands_of_events_over_the_years_never_fill_the_table(ctest_t *test) {
    shifts_roster *first = times_new(&times_first);
    CHECK(test, times_live(first, TIMES_MANY));
    CHECK_EQ_U64(test, times_held(first), SHIFTS_TIMES_CAP);
    CHECK(test, first->n_events == TIMES_MANY / TIMES_STAFFED && first->n_unapplied == 0);
    CHECK(test, times_is(first, TIMES_STAFFED + 1, SHIFTS_NIGHT_OVER) || times_known(first, TIMES_STAFFED + 1, times_start(TIMES_STAFFED + 1)));
}

static void t_two_runs_over_a_full_table_end_the_same(ctest_t *test) {
    shifts_roster *first = times_new(&times_first);
    shifts_roster *second = times_new(&times_second);
    CHECK(test, times_live(first, TIMES_TWICE) && times_live(second, TIMES_TWICE));
    CHECK_EQ_U64(test, times_held(first), SHIFTS_TIMES_CAP);
    CHECK_EQ_MEM(test, first, sizeof *first, second, sizeof *second);
}

static void t_a_calendar_record_that_makes_no_sense_costs_the_night_and_no_shift(ctest_t *test) {
    static const int64_t spans[][2] = {{0, 5}, {-7, 5}, {9, 8}, {INT64_MIN, INT64_MAX}, {INT64_MAX, INT64_MIN}, {5, INT64_MAX}};
    for (uint32_t index = 0; index < sizeof spans / sizeof spans[0]; index++) {
        shifts_roster *roster = times_new(&times_first);
        calendar_event_set event = times_event(1, times_start(1));
        times_fold(roster, SHIFTS_SLOT_EVENT_SET, &event, times_begin);
        times_row(roster, 1);
        event.start_utc = spans[index][0];
        event.end_utc = spans[index][1];
        times_fold(roster, SHIFTS_SLOT_EVENT_SET, &event, times_begin);
        times_remove(roster, 1);
        CHECK(test, times_is(roster, 1, SHIFTS_NIGHT_UNKNOWN) && times_held(roster) == 0);
        CHECK(test, roster->n_events == 1 && roster->event[0].row[0].person == BENCH_ALEX);
        CHECK(test, roster->n_unapplied == 0 && roster->n_rejected == 0);
    }
}

static void t_a_question_without_a_roster_an_event_or_a_place_knows_no_night(ctest_t *test) {
    const uint8_t nobody[STAFF_ID_BYTES] = {0};
    venue_calendar_span span;
    CHECK_EQ_U64(test, shifts_last_times(NULL, nobody, &span), SHIFTS_NIGHT_UNKNOWN);
    CHECK_EQ_U64(test, shifts_last_times(times_new(&times_first), NULL, &span), SHIFTS_NIGHT_UNKNOWN);
    CHECK_EQ_U64(test, shifts_last_times(&times_first, nobody, NULL), SHIFTS_NIGHT_UNKNOWN);
    CHECK_EQ_U64(test, shifts_last_times(&times_first, nobody, &span), SHIFTS_NIGHT_UNKNOWN);
}

CTEST_SUITE("shifts_times",
    {"an_event_removed_before_its_start_leaves_its_times", t_an_event_removed_before_its_start_leaves_its_times_with_its_shift},
    {"a_removed_event_without_an_open_shift_has_no_place", t_an_event_removed_after_the_freeze_or_without_a_shift_holds_no_place},
    {"an_event_moved_and_then_removed_keeps_the_last_times", t_an_event_that_was_moved_and_then_removed_keeps_the_last_times},
    {"an_event_that_returns_is_as_if_it_never_went", t_an_event_that_returns_is_as_if_it_never_went},
    {"the_table_is_full_with_512_events_that_are_not_over", t_the_table_is_full_with_512_events_that_are_not_over},
    {"a_full_table_lets_the_oldest_night_that_is_over_go", t_a_full_table_lets_the_oldest_night_that_is_over_go},
    {"a_full_table_takes_no_event_that_is_over_or_of_no_known_time", t_a_full_table_takes_no_event_that_is_over_or_of_no_known_time},
    {"a_night_is_over_at_the_very_second_of_its_end", t_a_night_is_over_at_the_very_second_of_its_end},
    {"an_event_that_ends_at_the_second_of_its_record_takes_no_place", t_an_event_that_ends_at_the_second_of_its_record_takes_no_place},
    {"thousands_of_events_over_the_years_never_fill_the_table", t_thousands_of_events_over_the_years_never_fill_the_table},
    {"two_runs_over_a_full_table_end_the_same", t_two_runs_over_a_full_table_end_the_same},
    {"a_senseless_calendar_record_costs_the_night_and_no_shift", t_a_calendar_record_that_makes_no_sense_costs_the_night_and_no_shift},
    {"a_question_without_a_place_knows_no_night", t_a_question_without_a_roster_an_event_or_a_place_knows_no_night})
