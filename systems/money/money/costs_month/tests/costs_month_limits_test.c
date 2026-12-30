#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_month/tests/costs_month_kit.h"

static uint32_t a_night_line(void) {
    kit_month_reset();
    (void)kit_vat(0, 0, MONEY_COSTS_INCOME_ALL);
    return costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
}

static void t_more_events_than_fit_are_told(ctest_t *test) {
    const costs_month *month;
    uint32_t line = a_night_line();
    (void)kit_rate(line, 100, 0);
    for (uint8_t number = 1; number <= COSTS_NIGHT_EVENTS_CAP + 1; number++) kit_event(number, KIT_JANUARY, 1);
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK((test), (month->gaps & COSTS_MONTH_GAP_LIMIT) != 0);
    CHECK((test), (month->gaps & COSTS_MONTH_GAP_NIGHT_COST) != 0);
}

static int64_t ahead_of(uint8_t events) {
    uint32_t line;
    kit_month_reset();
    line = costs_night_kit_line(MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_IS_COST);
    for (uint8_t number = 1; number <= events; number++) {
        kit_event(number, KIT_JANUARY + 1, 1);
        (void)kit_entry((kit_said){line, KIT_JANUARY + 1, number, 0, MONEY_COSTS_ENTRY_REAL, 100});
    }
    return kit_month(KIT_JANUARY, KIT_JANUARY)->ahead_cents;
}

static void t_the_costs_ahead_hold_every_event(ctest_t *test) {
    CHECK_EQ_I64(test, ahead_of(1), 100);
    CHECK_EQ_I64(test, ahead_of(COSTS_NIGHT_EVENTS_CAP + 1), 100 * (COSTS_NIGHT_EVENTS_CAP + 1));
}

static void t_an_overflow_gives_no_result_and_never_wraps(ctest_t *test) {
    const costs_month *month;
    uint32_t line = a_night_line();
    (void)kit_bill((kit_said){line, KIT_JANUARY, 0, 0, 0, INT64_MAX});
    (void)kit_bill((kit_said){line, KIT_JANUARY + 1, 0, 0, 0, INT64_MAX});
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK(test, !month->sums_known);
    CHECK(test, !month->left_known);
    CHECK_EQ_I64(test, month->night_cents, 0);
    CHECK((test), (month->gaps & COSTS_MONTH_GAP_OVERFLOW) != 0);
    line = a_night_line();
    kit_goods.net_cents = INT64_MIN;
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK(test, !month->left_known);
    CHECK((test), (month->gaps & COSTS_MONTH_GAP_OVERFLOW) != 0);
    (void)a_night_line();
    kit_sales(KIT_JANUARY, INT64_MIN, 0, 0);
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK(test, !month->sums_known);
}

static void t_a_full_book_of_replaced_entries_reads_what_still_stands(ctest_t *test) {
    const costs_month *month;
    uint32_t half = COSTS_ENTRIES_CAP / 2;
    kit_month_reset();
    for (uint32_t line = 1; line <= COSTS_LINES_CAP; line++) (void)kit_month_line(MONEY_COSTS_IS_COST, 0);
    for (uint32_t index = 0; index < half; index++) {
        uint32_t line = index % COSTS_LINES_CAP + 1;
        (void)kit_entry((kit_said){line, KIT_MARCH, 0, 0, MONEY_COSTS_ENTRY_REAL, 5});
    }
    for (uint32_t index = 0; index < half; index++) {
        uint32_t line = index % COSTS_LINES_CAP + 1;
        (void)kit_entry((kit_said){line, KIT_MARCH, 0, 0, MONEY_COSTS_ENTRY_TAKEN_BACK, 0});
        kit_book.entry[kit_book.n_entries - 1].said.replaces = kit_book.entry[index].said.fact;
    }
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK_EQ_U64(test, month->n_rows, COSTS_LINES_CAP);
    CHECK_EQ_U64(test, month->n_unknown_rows, COSTS_LINES_CAP);
    kit_book.entry[COSTS_ENTRIES_CAP - 1].said.state = MONEY_COSTS_ENTRY_REAL;
    kit_book.entry[COSTS_ENTRIES_CAP - 1].said.replaces = 0;
    CHECK_EQ_U64(test, kit_month(KIT_JANUARY, KIT_MARCH)->n_rows, COSTS_LINES_CAP - 1);
}

static void t_a_full_month_keeps_every_night(ctest_t *test) {
    const costs_month *month;
    uint32_t line = a_night_line();
    (void)kit_rate(line, 100, 0);
    for (uint8_t number = 0; number < COSTS_MONTH_NIGHTS_CAP; number++) kit_event((number + 1) & UINT8_MAX, KIT_JANUARY + number, 1);
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK_EQ_U64(test, month->n_nights, COSTS_MONTH_NIGHTS_CAP);
    CHECK_EQ_I64(test, month->night_cents, 100 * COSTS_MONTH_NIGHTS_CAP);
}

CTEST_SUITE("costs_month_limits",
            {"more_events_than_fit_are_told", t_more_events_than_fit_are_told},
            {"the_costs_ahead_hold_every_event", t_the_costs_ahead_hold_every_event},
            {"an_overflow_gives_no_result_and_never_wraps", t_an_overflow_gives_no_result_and_never_wraps},
            {"a_full_book_of_replaced_entries_reads_what_still_stands",
             t_a_full_book_of_replaced_entries_reads_what_still_stands},
            {"a_full_month_keeps_every_night", t_a_full_month_keeps_every_night})
