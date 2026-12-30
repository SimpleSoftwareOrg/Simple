#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs/tests/costs_kit.h"

static costs_book book;
static kit_night night;

static uint32_t new_line(uint8_t how) {
    kit_fresh(&book);
    kit_night_clear(&night);
    return kit_book_line(&book, how);
}

static void rate(uint32_t line, uint8_t series, int32_t since, int64_t cents) {
    (void)kit_rate_said(&book, (kit_rate){.line = line, .series = series, .since = since, .days = KIT_EVERY_DAY, .cents = cents});
}

static costs_source source_on(uint32_t line, int32_t day) {
    return kit_source(&book, &night, &(kit_spot){line, day, 0, 0});
}

static void two_events(uint32_t line, uint32_t number) {
    rate(line, 0, KIT_NOVEMBER_THURSDAY, 1000);
    (void)kit_usual(&book, line, 5, number);
    kit_night_event(&night, 1, 5);
    kit_night_event(&night, 2, 6);
}

static void t_hours_go_by_the_night(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_HOUR);
    two_events(line, 6);
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).from, COSTS_FROM_USUAL);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 6000);
    CHECK(test, source_on(line, KIT_THURSDAY).estimated);
}

static void t_no_hours_beside_an_unsaid_number(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_HOUR);
    two_events(line, 0);
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).from, COSTS_FROM_UNKNOWN);
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).why, COSTS_WHY_NOT_KNOWN);
    (void)kit_usual(&book, line, 6, 0);
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).from, COSTS_FROM_USUAL);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 0);
}

static void t_a_night_takes_the_larger_of_the_number_and_one(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_NIGHT);
    two_events(line, 2);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 2000);
    line = new_line(MONEY_COSTS_PER_NIGHT);
    two_events(line, 0);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 1000);
}

static void vat_said(money_costs_income_vat_set fact) {
    fact.fact = book.last_fact + 1;
    fact.since_day = KIT_NOVEMBER_THURSDAY;
    costs_book_on_income_vat_set(&book, &kit_head, &fact);
}

static void t_a_newer_vat_takes_only_what_it_speaks_for(ctest_t *test) {
    (void)new_line(MONEY_COSTS_PER_NIGHT);
    vat_said((money_costs_income_vat_set){.said = 3, .bar_vat = 2000, .door_vat = 900,
                                        .state = MONEY_COSTS_INCOME_VAT_IS_SET,
                                        .replaces = 0});
    vat_said((money_costs_income_vat_set){.said = 2, .bar_vat = 0, .door_vat = 2000,
                                        .state = MONEY_COSTS_INCOME_VAT_IS_SET,
                                        .replaces = book.last_fact});
    CHECK_EQ_U64(test, costs_income_vat(&book, KIT_THURSDAY).bar_vat, 2000);
    CHECK_EQ_U64(test, costs_income_vat(&book, KIT_THURSDAY).door_vat, 2000);
    (void)new_line(MONEY_COSTS_PER_NIGHT);
    vat_said((money_costs_income_vat_set){.said = 3, .bar_vat = 2000, .door_vat = 900,
                                        .state = MONEY_COSTS_INCOME_VAT_IS_SET,
                                        .replaces = 0});
    vat_said((money_costs_income_vat_set){.said = 2, .bar_vat = 0, .door_vat = 0,
                                        .state = MONEY_COSTS_INCOME_VAT_IS_WITHDRAWN,
                                        .replaces = book.last_fact});
    CHECK_EQ_U64(test, costs_income_vat(&book, KIT_THURSDAY).said, MONEY_COSTS_INCOME_BAR);
    CHECK_EQ_U64(test, costs_income_vat(&book, KIT_THURSDAY).bar_vat, 2000);
}

static uint32_t back_for_one_kind(uint8_t series) {
    uint32_t line = new_line(MONEY_COSTS_PER_PERSON_NIGHT);
    rate(line, 0, KIT_NOVEMBER_THURSDAY, 4000);
    (void)kit_book_position(&book, line, KIT_NOVEMBER_THURSDAY, MONEY_COSTS_POSITION_IS_SET);
    (void)kit_rate_said(&book, (kit_rate){.line = line, .since = KIT_DECEMBER_FIRST, .state = MONEY_COSTS_RATE_IS_ENDED});
    rate(line, 5, KIT_THURSDAY, 5000);
    kit_night_event(&night, 1, series);
    return line;
}

static void t_a_line_back_for_one_kind_holds_its_position(ctest_t *test) {
    uint32_t line = back_for_one_kind(5);
    kit_night_shift(&night, 1, 9, 4000);
    CHECK(test, !costs_line_ended(&book, line, KIT_FRIDAY));
    CHECK_EQ_U64(test, costs_position_owner(&book, KIT_POSITION, KIT_FRIDAY), line);
    CHECK_EQ_I64(test, source_on(line, KIT_FRIDAY).cents, 5000);
}

static void t_another_kind_of_that_line_says_no_rate(ctest_t *test) {
    uint32_t line = back_for_one_kind(6);
    CHECK_EQ_U64(test, source_on(line, KIT_FRIDAY).from, COSTS_FROM_UNKNOWN);
    kit_night_shift(&night, 1, 9, 4000);
    CHECK_EQ_U64(test, source_on(line, KIT_FRIDAY).why, COSTS_WHY_NO_RATE);
    CHECK_EQ_U64(test, source_on(line, KIT_FRIDAY).from, COSTS_FROM_UNKNOWN);
}

static void t_a_month_before_the_first_rate_says_no_rate(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_MONTH);
    rate(line, 0, KIT_JANUARY_FIRST, 90000);
    (void)kit_book_position(&book, line, KIT_NOVEMBER_FIRST, MONEY_COSTS_POSITION_IS_SET);
    kit_night_event(&night, 1, 5);
    kit_night_shift(&night, 1, 9, 4000);
    CHECK_EQ_U64(test, source_on(line, KIT_DECEMBER_FIRST).why, COSTS_WHY_NO_RATE);
    CHECK_EQ_I64(test, source_on(line, KIT_JANUARY_FIRST).cents, 90000);
}

CTEST_SUITE("costs_answers", {"hours_go_by_the_night", t_hours_go_by_the_night},
            {"no_hours_beside_unsaid", t_no_hours_beside_an_unsaid_number},
            {"a_night_takes_the_larger_number", t_a_night_takes_the_larger_of_the_number_and_one},
            {"a_newer_vat_takes_what_it_says", t_a_newer_vat_takes_only_what_it_speaks_for},
            {"a_line_back_for_one_kind", t_a_line_back_for_one_kind_holds_its_position},
            {"another_kind_says_no_rate", t_another_kind_of_that_line_says_no_rate},
            {"a_month_before_the_first_rate", t_a_month_before_the_first_rate_says_no_rate})
