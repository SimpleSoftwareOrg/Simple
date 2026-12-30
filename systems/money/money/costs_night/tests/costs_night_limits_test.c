#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_night/tests/costs_night_kit.h"

static uint32_t a_night_line(void) {
    kit_reset();
    kit_sales(KIT_DAY, 0, 0, 0);
    return kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
}

static void t_more_events_than_fit_leave_left_not_known(ctest_t *test) {
    uint32_t line = a_night_line();
    const costs_night *night;
    (void)kit_rate(line, 100, 0);
    for (uint8_t number = 1; number <= COSTS_NIGHT_EVENTS_CAP; number++) kit_event(number, KIT_DAY, 1);
    CHECK(test, kit_reckon(KIT_DAY)->left_known);
    kit_event(COSTS_NIGHT_EVENTS_CAP + 1, KIT_DAY, 1);
    night = kit_reckon(KIT_DAY);
    CHECK_EQ_U64(test, night->reasons, COSTS_NIGHT_LEFT_LIMIT | COSTS_NIGHT_LEFT_UNKNOWN_ROW);
    CHECK_EQ_U64(test, kit_row(night, line)->why, COSTS_NIGHT_WHY_LIMIT);
}

static uint32_t a_crowded_door(uint8_t events) {
    uint32_t line = a_night_line();
    kit_book.line[line - 1].how = MONEY_COSTS_PER_PERSON_EVENT;
    (void)kit_rate(line, 4000, 0);
    (void)kit_position(line, KIT_DOORMAN);
    for (uint8_t number = 1; number <= events; number++) {
        kit_event(number, KIT_DAY, 1);
        kit_shift(number, KIT_DOORMAN, number, 4000);
    }
    return line;
}

static void t_a_line_per_event_counts_every_event(ctest_t *test) {
    uint32_t line = a_crowded_door(COSTS_NIGHT_EVENTS_CAP);
    static costs_night_place places[COSTS_NIGHT_EVENTS_CAP + 3];
    CHECK_EQ_I64(test, kit_row(kit_reckon(KIT_DAY), line)->cents, 4000 * COSTS_NIGHT_EVENTS_CAP);
    line = a_crowded_door(COSTS_NIGHT_EVENTS_CAP + 2);
    (void)kit_entry((kit_said){line, KIT_DAY, COSTS_NIGHT_EVENTS_CAP + 2, 0, MONEY_COSTS_ENTRY_REAL, 700});
    CHECK(test, kit_row(kit_reckon(KIT_DAY), line)->known);
    CHECK_EQ_I64(test, kit_row(kit_reckon(KIT_DAY), line)->cents, 4000 * (COSTS_NIGHT_EVENTS_CAP + 1) + 700);
    CHECK_EQ_I64(test, kit_row(kit_reckon(KIT_DAY), line)->entered_cents, 700);
    CHECK_EQ_U64(test, kit_places(KIT_DAY, line, places, COSTS_NIGHT_EVENTS_CAP + 3), COSTS_NIGHT_EVENTS_CAP + 2);
    CHECK(test, (kit_reckon(KIT_DAY)->reasons & COSTS_NIGHT_LEFT_LIMIT) != 0);
}

static void t_every_event_gone_from_the_calendar_keeps_its_entry(ctest_t *test) {
    uint32_t line = a_crowded_door(COSTS_NIGHT_EVENTS_CAP + 1);
    for (uint8_t number = 1; number <= COSTS_NIGHT_EVENTS_CAP + 1; number++) {
        (void)kit_entry((kit_said){line, KIT_DAY, number, 0, MONEY_COSTS_ENTRY_REAL, 100});
        (void)kit_entry((kit_said){line, KIT_DAY, number, 1, MONEY_COSTS_ENTRY_REAL, 10});
        kit_drop(number);
    }
    CHECK_EQ_I64(test, kit_row(kit_reckon(KIT_DAY), line)->cents, 110 * (COSTS_NIGHT_EVENTS_CAP + 1));
    CHECK_EQ_U64(test, kit_reckon(KIT_DAY)->reasons & COSTS_NIGHT_LEFT_LIMIT, 0);
}

static void t_a_rest_of_cancelled_events_is_no_live_one(ctest_t *test) {
    costs_night_cursor cursor = {.step = 0};
    costs_night_event met;
    uint32_t live = 0;
    uint32_t cancelled = 0;
    (void)a_night_line();
    for (uint8_t number = 1; number <= 2 * COSTS_NIGHT_EVENTS_CAP + 1; number++) {
        kit_event(number, KIT_DAY, 1);
        if (number > 1) kit_cancel(number);
    }
    while (costs_night_next_event(&kit_venue, KIT_DAY, &cursor, &met)) {
        if (met.cancelled) cancelled++;
        else live++;
    }
    CHECK_EQ_U64(test, live, 1);
    CHECK_EQ_U64(test, cancelled, 2 * COSTS_NIGHT_EVENTS_CAP);
}

static void t_more_shifts_than_fit_are_told(ctest_t *test) {
    uint32_t line = a_night_line();
    const costs_night *night;
    uint32_t person = 1;
    (void)kit_entry((kit_said){line, KIT_DAY, 0, 0, MONEY_COSTS_ENTRY_REAL, 100});
    for (uint8_t number = 1; number <= 5; number++) {
        kit_event(number, KIT_DAY, 1);
        for (uint32_t place = 0; place < MONEY_VENUE_PER_EVENT; place++) kit_shift(number, KIT_BAR, person++, 1);
    }
    night = kit_reckon(KIT_DAY);
    CHECK(test, (night->reasons & COSTS_NIGHT_LEFT_LIMIT) != 0);
    CHECK(test, kit_row(night, line)->known);
    CHECK(test, !night->left_known);
}

static void t_an_overflow_is_not_known_and_never_wrapped(ctest_t *test) {
    uint32_t line = a_night_line();
    const costs_night *night;
    (void)kit_bill((kit_said){line, KIT_DAY, 0, 0, 0, INT64_MAX});
    (void)kit_bill((kit_said){line, KIT_DAY, 0, 1, 0, 1});
    night = kit_reckon(KIT_DAY);
    CHECK_EQ_U64(test, kit_row(night, line)->why, COSTS_NIGHT_WHY_OVERFLOW);
    CHECK(test, !night->left_known);
    line = a_night_line();
    (void)kit_bill((kit_said){line, KIT_DAY, 0, 0, 0, INT64_MAX});
    (void)kit_bill((kit_said){kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST), KIT_DAY, 0, 0, 0, 1});
    night = kit_reckon(KIT_DAY);
    CHECK(test, !night->cost_known);
    CHECK_EQ_I64(test, night->cost_cents, 0);
    CHECK_EQ_U64(test, night->reasons, COSTS_NIGHT_LEFT_OVERFLOW);
    a_night_line();
    kit_sales_state.nights[0].bar_cents = INT64_MIN;
    night = kit_reckon(KIT_DAY);
    CHECK_EQ_U64(test, night->income.state, COSTS_NIGHT_SALES_ABSENT);
    CHECK(test, (night->reasons & COSTS_NIGHT_LEFT_OVERFLOW) != 0);
}

static void t_a_day_out_of_range_is_refused(ctest_t *test) {
    a_night_line();
    CHECK(test, (kit_reckon(INT32_MAX)->reasons & COSTS_NIGHT_LEFT_LIMIT) != 0);
    CHECK_EQ_U64(test, kit_places(INT32_MIN, 1, NULL, 0), 0);
}

CTEST_SUITE("costs_night_limits",
            {"more_events_than_fit_leave_left_not_known", t_more_events_than_fit_leave_left_not_known},
            {"a_line_per_event_counts_every_event", t_a_line_per_event_counts_every_event},
            {"every_event_gone_from_the_calendar_keeps_its_entry", t_every_event_gone_from_the_calendar_keeps_its_entry},
            {"a_rest_of_cancelled_events_is_no_live_one", t_a_rest_of_cancelled_events_is_no_live_one},
            {"more_shifts_than_fit_are_told", t_more_shifts_than_fit_are_told},
            {"an_overflow_is_not_known_and_never_wrapped", t_an_overflow_is_not_known_and_never_wrapped},
            {"a_day_out_of_range_is_refused", t_a_day_out_of_range_is_refused})
