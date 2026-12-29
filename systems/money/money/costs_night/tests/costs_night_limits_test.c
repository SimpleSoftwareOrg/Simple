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
            {"more_shifts_than_fit_are_told", t_more_shifts_than_fit_are_told},
            {"an_overflow_is_not_known_and_never_wrapped", t_an_overflow_is_not_known_and_never_wrapped},
            {"a_day_out_of_range_is_refused", t_a_day_out_of_range_is_refused})
