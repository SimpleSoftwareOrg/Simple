#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_month/tests/costs_month_kit.h"

static void t_rent_by_rate_then_entry_then_bill(ctest_t *test) {
    uint32_t line;
    const costs_month *month;
    kit_month_reset();
    line = kit_month_line(MONEY_COSTS_IS_COST, 1000);
    month = kit_month(KIT_JANUARY, KIT_JANUARY);
    CHECK_EQ_I64(test, kit_month_row(month, line)->cents, 1000);
    CHECK_EQ_U64(test, kit_month_row(month, line)->from, COSTS_FROM_RATE);
    (void)kit_entry((kit_said){line, KIT_JANUARY, 0, 0, MONEY_COSTS_ENTRY_ESTIMATED, 1100});
    month = kit_month(KIT_JANUARY, KIT_JANUARY);
    CHECK_EQ_I64(test, month->month_cents, 1100);
    CHECK(test, kit_month_row(month, line)->estimated);
    (void)kit_bill((kit_said){line, KIT_JANUARY, 0, 0, 0, 1234});
    month = kit_month(KIT_JANUARY, KIT_JANUARY);
    CHECK_EQ_I64(test, month->month_cents, 1234);
    CHECK_EQ_U64(test, kit_month_row(month, line)->from, COSTS_FROM_BILL);
    (void)kit_bill((kit_said){line, KIT_JANUARY, 0, 1, 0, 6});
    month = kit_month(KIT_JANUARY, KIT_JANUARY);
    CHECK_EQ_I64(test, month->month_cents, 1240);
    CHECK_EQ_U64(test, kit_month_row(month, line)->places, 2);
}

static void t_a_part_alone_leaves_the_rent_not_known(ctest_t *test) {
    uint32_t line;
    const costs_month *month;
    kit_month_reset();
    line = kit_month_line(MONEY_COSTS_IS_COST, 1000);
    (void)kit_entry((kit_said){line, KIT_JANUARY, 0, 1, MONEY_COSTS_ENTRY_REAL, 30});
    month = kit_month(KIT_JANUARY, KIT_JANUARY);
    CHECK_EQ_U64(test, month->gaps & COSTS_MONTH_GAP_MONTH_COST, COSTS_MONTH_GAP_MONTH_COST);
    CHECK_EQ_U64(test, month->n_unknown_rows, 1);
    CHECK_EQ_I64(test, month->month_cents, 30);
}

static void require_missing(ctest_t *test, const costs_month *month, uint32_t line) {
    const costs_night_row *row = kit_month_row(month, line);
    CHECK_EQ_U64(test, row->line, line);
    CHECK(test, !row->known);
    CHECK_EQ_U64(test, row->why, COSTS_WHY_NOT_KNOWN);
    CHECK_EQ_U64(test, row->places, 1);
    CHECK_EQ_I64(test, row->cents, 0);
    CHECK_EQ_U64(test, month->n_unknown_rows, 1);
    CHECK_EQ_U64(test, month->gaps & COSTS_MONTH_GAP_MONTH_COST, COSTS_MONTH_GAP_MONTH_COST);
}

static void t_a_line_never_given_an_amount_is_not_known(ctest_t *test) {
    uint32_t line;
    kit_month_reset();
    line = kit_month_line(MONEY_COSTS_IS_COST, 0);
    require_missing(test, kit_month(KIT_JANUARY, KIT_JANUARY), line);
}

static void t_a_bill_of_one_month_leaves_the_next_not_known(ctest_t *test) {
    uint32_t line;
    uint32_t rent;
    const costs_month *month;
    kit_month_reset();
    rent = kit_month_line(MONEY_COSTS_IS_COST, 1000);
    line = kit_month_line(MONEY_COSTS_IS_COST, 0);
    (void)kit_bill((kit_said){line, KIT_JANUARY, 0, 0, 0, 70});
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK_EQ_I64(test, month->month_cents, 1070);
    CHECK_EQ_U64(test, month->n_unknown_rows, 0);
    month = kit_month(KIT_FEBRUARY, KIT_MARCH);
    require_missing(test, month, line);
    CHECK_EQ_I64(test, month->month_cents, 1000);
    CHECK_EQ_I64(test, kit_month_row(month, rent)->cents, 1000);
}

static void t_a_line_that_begins_later_or_has_ended_is_silent(ctest_t *test) {
    uint32_t later;
    uint32_t ended;
    kit_month_reset();
    later = kit_month_line(MONEY_COSTS_IS_COST, 0);
    (void)kit_entry((kit_said){later, KIT_MARCH, 0, 0, MONEY_COSTS_ENTRY_REAL, 5});
    ended = kit_month_line(MONEY_COSTS_IS_COST, 1000);
    (void)kit_rate(ended, 0, 0);
    kit_book.rate[kit_book.n_rates - 1].said.state = MONEY_COSTS_RATE_IS_ENDED;
    kit_book.rate[kit_book.n_rates - 1].said.since_day = KIT_JANUARY;
    CHECK_EQ_U64(test, kit_month(KIT_FEBRUARY, KIT_MARCH)->n_rows, 0);
    require_missing(test, kit_month(KIT_MARCH + 31, KIT_MARCH + 40), later);
}

static void t_a_line_is_missing_from_the_month_it_was_added_in(ctest_t *test) {
    uint32_t line;
    kit_month_reset();
    line = kit_month_line(MONEY_COSTS_IS_COST, 0);
    kit_book.line[line - 1].added_day = KIT_FEBRUARY;
    CHECK_EQ_U64(test, kit_month(KIT_JANUARY, KIT_MARCH)->n_rows, 0);
    CHECK_EQ_U64(test, kit_month(KIT_JANUARY, KIT_MARCH)->gaps & COSTS_MONTH_GAP_MONTH_COST, 0);
    require_missing(test, kit_month(KIT_FEBRUARY, KIT_MARCH), line);
    kit_book.line[line - 1].added_day = KIT_LAST_OF_JANUARY;
    require_missing(test, kit_month(KIT_JANUARY, KIT_MARCH), line);
}

static void t_an_amount_for_an_earlier_month_opens_the_line_there(ctest_t *test) {
    uint32_t line;
    kit_month_reset();
    line = kit_month_line(MONEY_COSTS_IS_COST, 0);
    kit_book.line[line - 1].added_day = KIT_MARCH + 5;
    (void)kit_entry((kit_said){line, KIT_JANUARY, 0, 0, MONEY_COSTS_ENTRY_REAL, 5});
    CHECK_EQ_U64(test, kit_month(KIT_DECEMBER, KIT_MARCH)->n_rows, 0);
    CHECK_EQ_I64(test, kit_month_row(kit_month(KIT_JANUARY, KIT_MARCH), line)->cents, 5);
    require_missing(test, kit_month(KIT_FEBRUARY, KIT_MARCH), line);
}

static void t_what_was_taken_back_is_not_said(ctest_t *test) {
    uint32_t line;
    uint32_t first;
    kit_month_reset();
    line = kit_month_line(MONEY_COSTS_IS_COST, 0);
    first = kit_entry((kit_said){line, KIT_MARCH, 0, 0, MONEY_COSTS_ENTRY_REAL, 5});
    (void)kit_entry((kit_said){line, KIT_MARCH, 0, 0, MONEY_COSTS_ENTRY_TAKEN_BACK, 0});
    kit_book.entry[kit_book.n_entries - 1].said.replaces = first;
    require_missing(test, kit_month(KIT_JANUARY, KIT_JANUARY), line);
}

static void t_a_line_that_comes_once_and_an_amount_of_nothing(ctest_t *test) {
    uint32_t nothing;
    const costs_month *month;
    kit_month_reset();
    (void)kit_month_line(MONEY_COSTS_IS_ONCE, 0);
    nothing = kit_month_line(MONEY_COSTS_IS_COST, 0);
    (void)kit_rate(nothing, 0, 0);
    month = kit_month(KIT_JANUARY, KIT_JANUARY);
    CHECK_EQ_U64(test, month->n_rows, 1);
    CHECK(test, kit_month_row(month, nothing)->known);
    CHECK_EQ_U64(test, month->n_unknown_rows, 0);
}

static void t_an_investment_without_an_amount_stays_below(ctest_t *test) {
    const costs_month *month;
    kit_month_reset();
    (void)kit_month_line(MONEY_COSTS_IS_INVESTMENT, 0);
    month = kit_month(KIT_JANUARY, KIT_JANUARY);
    CHECK_EQ_U64(test, month->n_below, 1);
    CHECK(test, !month->below[0].known);
    CHECK_EQ_U64(test, month->gaps & COSTS_MONTH_GAP_MONTH_COST, 0);
    CHECK_EQ_U64(test, month->n_unknown_rows, 0);
}

static void t_comes_once_counts_in_its_month_only(ctest_t *test) {
    uint32_t line;
    kit_month_reset();
    line = kit_month_line(MONEY_COSTS_IS_ONCE, 0);
    (void)kit_entry((kit_said){line, KIT_FEBRUARY, 0, 0, MONEY_COSTS_ENTRY_REAL, 500});
    CHECK_EQ_I64(test, kit_month(KIT_JANUARY, KIT_MARCH)->month_cents, 0);
    CHECK_EQ_I64(test, kit_month(KIT_FEBRUARY, KIT_MARCH)->month_cents, 500);
    CHECK_EQ_U64(test, kit_month(KIT_MARCH, KIT_MARCH + 40)->n_rows, 0);
}

static void t_an_investment_on_a_night_and_in_the_month_is_below(ctest_t *test) {
    uint32_t night_line;
    uint32_t month_line;
    const costs_month *month;
    kit_month_reset();
    night_line = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_INVESTMENT);
    month_line = kit_month_line(MONEY_COSTS_IS_INVESTMENT, 700);
    kit_event(1, KIT_JANUARY + 1, 1);
    (void)kit_entry((kit_said){night_line, KIT_JANUARY + 1, 0, 0, MONEY_COSTS_ENTRY_REAL, 300});
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK_EQ_U64(test, month->n_below, 2);
    CHECK_EQ_U64(test, month->below[0].line, night_line);
    CHECK_EQ_I64(test, month->below[0].cents, 300);
    CHECK_EQ_U64(test, month->below[1].line, month_line);
    CHECK_EQ_I64(test, month->below[1].cents, 700);
    CHECK_EQ_I64(test, month->night_cents, 0);
    CHECK_EQ_I64(test, month->month_cents, 0);
    CHECK_EQ_U64(test, month->n_rows, 0);
}

static void t_months_end_where_the_calendar_does(ctest_t *test) {
    uint32_t line;
    kit_month_reset();
    line = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    (void)kit_entry((kit_said){line, KIT_MARCH - 1, 0, 0, MONEY_COSTS_ENTRY_REAL, 28});
    (void)kit_entry((kit_said){line, KIT_MARCH, 0, 0, MONEY_COSTS_ENTRY_REAL, 1});
    (void)kit_entry((kit_said){line, KIT_JANUARY - 1, 0, 0, MONEY_COSTS_ENTRY_REAL, 31});
    CHECK_EQ_I64(test, kit_month(KIT_FEBRUARY, KIT_MARCH + 40)->night_cents, 28);
    CHECK_EQ_I64(test, kit_month(KIT_DECEMBER, KIT_MARCH + 40)->night_cents, 31);
    CHECK_EQ_I64(test, kit_month(KIT_JANUARY, KIT_MARCH + 40)->night_cents, 0);
}

static void t_a_day_that_is_not_the_first_is_refused(ctest_t *test) {
    const costs_month *month;
    kit_month_reset();
    (void)kit_month_line(MONEY_COSTS_IS_COST, 1000);
    month = kit_month(KIT_JANUARY + 1, KIT_MARCH);
    CHECK_EQ_U64(test, month->gaps, COSTS_MONTH_GAP_LIMIT);
    CHECK_EQ_U64(test, month->n_rows, 0);
    CHECK(test, !month->has_lines);
    CHECK_EQ_U64(test, kit_month(-31, KIT_MARCH)->gaps, COSTS_MONTH_GAP_LIMIT);
    CHECK_EQ_U64(test, kit_month(INT32_MAX, KIT_MARCH)->gaps, COSTS_MONTH_GAP_LIMIT);
    CHECK_EQ_U64(test, kit_month(INT32_MIN, KIT_MARCH)->gaps, COSTS_MONTH_GAP_LIMIT);
}

CTEST_SUITE("costs_month_rows",
            {"rent_by_rate_then_entry_then_bill", t_rent_by_rate_then_entry_then_bill},
            {"a_part_alone_leaves_the_rent_not_known", t_a_part_alone_leaves_the_rent_not_known},
            {"a_line_never_given_an_amount_is_not_known", t_a_line_never_given_an_amount_is_not_known},
            {"a_bill_of_one_month_leaves_the_next_not_known", t_a_bill_of_one_month_leaves_the_next_not_known},
            {"a_line_that_begins_later_or_has_ended_is_silent", t_a_line_that_begins_later_or_has_ended_is_silent},
            {"a_line_is_missing_from_the_month_it_was_added_in", t_a_line_is_missing_from_the_month_it_was_added_in},
            {"an_amount_for_an_earlier_month_opens_the_line_there", t_an_amount_for_an_earlier_month_opens_the_line_there},
            {"what_was_taken_back_is_not_said", t_what_was_taken_back_is_not_said},
            {"a_line_that_comes_once_and_an_amount_of_nothing", t_a_line_that_comes_once_and_an_amount_of_nothing},
            {"an_investment_without_an_amount_stays_below", t_an_investment_without_an_amount_stays_below},
            {"comes_once_counts_in_its_month_only", t_comes_once_counts_in_its_month_only},
            {"an_investment_on_a_night_and_in_the_month_is_below", t_an_investment_on_a_night_and_in_the_month_is_below},
            {"months_end_where_the_calendar_does", t_months_end_where_the_calendar_does},
            {"a_day_that_is_not_the_first_is_refused", t_a_day_that_is_not_the_first_is_refused})
