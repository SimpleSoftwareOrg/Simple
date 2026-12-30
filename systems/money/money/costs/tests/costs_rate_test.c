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

static void rate_from(uint32_t line, int32_t since, int64_t cents) {
    (void)kit_rate_said(&book, (kit_rate){.line = line, .since = since, .days = KIT_EVERY_DAY, .cents = cents});
}

static costs_source source_on(uint32_t line, int32_t day) {
    return kit_source(&book, &night, &(kit_spot){line, day, 0, 0});
}

static void t_a_month_has_its_rate_from_the_start_day_until_the_end(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_MONTH);
    rate_from(line, KIT_DECEMBER_FIRST, 90000);
    CHECK_EQ_U64(test, source_on(line, KIT_DECEMBER_FIRST).from, COSTS_FROM_RATE);
    CHECK_EQ_I64(test, source_on(line, KIT_DECEMBER_FIRST).cents, 90000);
    CHECK(test, !source_on(line, KIT_DECEMBER_FIRST).estimated);
    CHECK_EQ_U64(test, source_on(line, KIT_NOVEMBER_FIRST).from, COSTS_FROM_NOTHING);
    (void)kit_rate_said(&book, (kit_rate){.line = line, .since = KIT_JANUARY_FIRST, .state = MONEY_COSTS_RATE_IS_ENDED});
    CHECK_EQ_U64(test, source_on(line, KIT_JANUARY_FIRST).from, COSTS_FROM_NOTHING);
    CHECK_EQ_I64(test, source_on(line, KIT_DECEMBER_FIRST).cents, 90000);
}

static void t_a_month_about_gives_way_to_bill_and_entry(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_MONTH);
    money_costs_bill_row row = kit_book_row(KIT_DECEMBER_FIRST, 0, 0, 800);
    (void)kit_rate_said(&book, (kit_rate){
        .line = line, .since = KIT_DECEMBER_FIRST, .days = KIT_EVERY_DAY, .cents = 900, .estimated = 1});
    CHECK(test, source_on(line, KIT_DECEMBER_FIRST).estimated);
    (void)kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_DECEMBER_FIRST, .cents = 700});
    CHECK_EQ_U64(test, source_on(line, KIT_DECEMBER_FIRST).from, COSTS_FROM_ENTRY);
    CHECK(test, !source_on(line, KIT_DECEMBER_FIRST).estimated);
    (void)kit_book_bill(&book, line, &row, 1);
    CHECK_EQ_U64(test, source_on(line, KIT_DECEMBER_FIRST).from, COSTS_FROM_BILL);
    CHECK_EQ_I64(test, source_on(line, KIT_DECEMBER_FIRST).cents, 800);
}

static void t_nobody_costs_nothing_with_and_without_a_rate(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_PERSON_NIGHT);
    (void)kit_usual(&book, line, 0, 0);
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).from, COSTS_FROM_USUAL);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 0);
    rate_from(line, KIT_DECEMBER_FIRST, 1100);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 0);
    CHECK(test, source_on(line, KIT_THURSDAY).estimated);
}

static void t_a_number_without_a_rate_has_no_rate(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_PERSON_NIGHT);
    (void)kit_usual(&book, line, 0, 2);
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).why, COSTS_WHY_NO_RATE);
    rate_from(line, KIT_DECEMBER_FIRST, 1100);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 2200);
}

static void t_friday_and_saturday_have_their_own_crew(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_PERSON_NIGHT);
    rate_from(line, KIT_DECEMBER_FIRST, 1100);
    (void)kit_usual_on(&book, line, &(kit_crew){0, KIT_FRIDAY_BIT, 2});
    (void)kit_usual_on(&book, line, &(kit_crew){0, KIT_SATURDAY_BIT, 3});
    CHECK_EQ_I64(test, source_on(line, KIT_FRIDAY).cents, 2200);
    CHECK_EQ_I64(test, source_on(line, KIT_SATURDAY).cents, 3300);
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).why, COSTS_WHY_NOT_KNOWN);
}

static void t_an_unsaid_event_counts_the_rate_once(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_NIGHT);
    rate_from(line, KIT_DECEMBER_FIRST, 1100);
    kit_night_event(&night, 1, 5);
    kit_night_event(&night, 2, 6);
    (void)kit_usual(&book, line, 5, 1);
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).from, COSTS_FROM_RATE);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 1100);
    (void)kit_usual(&book, line, 6, 0);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 1100);
}

static void t_a_rate_alone_counts_a_night_once_unless_nobody(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_NIGHT);
    rate_from(line, KIT_DECEMBER_FIRST, 1100);
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).from, COSTS_FROM_RATE);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 1100);
    CHECK(test, source_on(line, KIT_THURSDAY).estimated);
    (void)kit_usual(&book, line, 0, 0);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 0);
}

static void t_a_share_of_the_door_is_rounded_and_needs_the_door(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_SHARE_OF_DOOR);
    rate_from(line, KIT_DECEMBER_FIRST, 1250);
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).why, COSTS_WHY_NOT_KNOWN);
    night.around.door_known = true;
    night.around.door_net_cents = 10004;
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 1251);
    CHECK(test, source_on(line, KIT_THURSDAY).estimated);
    night.around.door_net_cents = -10004;
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, -1251);
    rate_from(line, KIT_THURSDAY, 0);
    night.around.door_known = false;
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).from, COSTS_FROM_RATE);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 0);
}

static void t_what_was_paid_replaces_a_share_also_above_the_door(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_SHARE_OF_DOOR);
    rate_from(line, KIT_DECEMBER_FIRST, 15000);
    night.around.door_known = true;
    night.around.door_net_cents = 10000;
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 15000);
    (void)kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_THURSDAY, .cents = 20000});
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).from, COSTS_FROM_ENTRY);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 20000);
}

static void t_empty_places_leave_the_usual_crew(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_PERSON_NIGHT);
    rate_from(line, KIT_DECEMBER_FIRST, 1100);
    (void)kit_book_position(&book, line, KIT_NOVEMBER_THURSDAY, MONEY_COSTS_POSITION_IS_SET);
    kit_night_shift(&night, 1, 0, -1);
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).why, COSTS_WHY_NOT_KNOWN);
    (void)kit_usual(&book, line, 0, 2);
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).from, COSTS_FROM_USUAL);
    kit_night_shift(&night, 1, 9, -1);
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).from, COSTS_FROM_SHIFTS);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 1100);
}

static void t_missing_hours_leave_the_usual_number(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_HOUR);
    rate_from(line, KIT_DECEMBER_FIRST, 1100);
    (void)kit_book_position(&book, line, KIT_NOVEMBER_THURSDAY, MONEY_COSTS_POSITION_IS_SET);
    kit_night_shift(&night, 0, 9, -1);
    night.shifts[0].quarters = 0;
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).why, COSTS_WHY_NOT_KNOWN);
    (void)kit_usual(&book, line, 0, 2);
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).from, COSTS_FROM_USUAL);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 2200);
}

static void t_the_vat_of_a_rate_and_an_entry_stands_beside_the_sum(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_NIGHT);
    (void)kit_rate_said(&book, (kit_rate){
        .line = line, .since = KIT_DECEMBER_FIRST, .days = KIT_EVERY_DAY, .cents = 1100, .vat = 1900});
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 924);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).vat_cents, 176);
    (void)kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_THURSDAY, .cents = -2350, .vat = 900});
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, -2156);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).vat_cents, -194);
    (void)kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_FRIDAY, .cents = -3, .vat = 10000});
    CHECK_EQ_I64(test, source_on(line, KIT_FRIDAY).cents, -2);
    CHECK_EQ_I64(test, source_on(line, KIT_FRIDAY).vat_cents, -1);
}

static void t_a_cost_that_comes_once_is_never_proposed(ctest_t *test) {
    uint32_t line;
    kit_fresh(&book);
    kit_night_clear(&night);
    line = kit_line_of(&book, MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_ONCE);
    rate_from(line, KIT_DECEMBER_FIRST, 1100);
    (void)kit_usual(&book, line, 0, 2);
    (void)kit_book_position(&book, line, KIT_NOVEMBER_THURSDAY, MONEY_COSTS_POSITION_IS_SET);
    kit_night_shift(&night, 1, 9, 500);
    CHECK_EQ_U64(test, costs_position_owner(&book, KIT_POSITION, KIT_THURSDAY), 0);
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).from, COSTS_FROM_NOTHING);
    (void)kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_THURSDAY, .cents = 700});
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 700);
    CHECK(test, source_on(line, KIT_THURSDAY).counted);
    CHECK_EQ_U64(test, source_on(line, KIT_FRIDAY).from, COSTS_FROM_NOTHING);
    CHECK(test, !costs_below_result(&book.line[line - 1]));
}

static void t_the_vat_of_the_income_holds_from_its_day_until_replaced(ctest_t *test) {
    uint32_t first;
    kit_fresh(&book);
    CHECK(test, costs_income_vat(&book, KIT_THURSDAY).said == 0);
    first = kit_income(&book, KIT_DECEMBER_FIRST, 1900, 0);
    CHECK(test, costs_income_vat(&book, KIT_NOVEMBER_THURSDAY).said == 0);
    CHECK_EQ_U64(test, costs_income_vat(&book, KIT_THURSDAY).door_vat, 1900);
    CHECK_EQ_U64(test, costs_income_vat(&book, KIT_THURSDAY).bar_vat, 900);
    (void)kit_income(&book, KIT_FRIDAY, 700, 0);
    CHECK_EQ_U64(test, costs_income_vat(&book, KIT_THURSDAY).door_vat, 1900);
    CHECK_EQ_U64(test, costs_income_vat(&book, KIT_SATURDAY).door_vat, 700);
    CHECK_EQ_U64(test, costs_income_vat(&book, KIT_THURSDAY).said, MONEY_COSTS_INCOME_BAR | MONEY_COSTS_INCOME_DOOR);
    (void)kit_income(&book, KIT_DECEMBER_FIRST, 500, first);
    CHECK_EQ_U64(test, costs_income_vat(&book, KIT_THURSDAY).door_vat, 500);
}

CTEST_SUITE("costs_rate",
            {"the_vat_of_the_income_holds_from_its_day_until_replaced", t_the_vat_of_the_income_holds_from_its_day_until_replaced},
            {"a_month_has_its_rate_from_the_start_day_until_the_end", t_a_month_has_its_rate_from_the_start_day_until_the_end},
            {"a_month_about_gives_way_to_bill_and_entry", t_a_month_about_gives_way_to_bill_and_entry},
            {"nobody_costs_nothing_with_and_without_a_rate", t_nobody_costs_nothing_with_and_without_a_rate},
            {"a_number_without_a_rate_has_no_rate", t_a_number_without_a_rate_has_no_rate},
            {"friday_and_saturday_have_their_own_crew", t_friday_and_saturday_have_their_own_crew},
            {"an_unsaid_event_counts_the_rate_once", t_an_unsaid_event_counts_the_rate_once},
            {"a_rate_alone_counts_a_night_once_unless_nobody", t_a_rate_alone_counts_a_night_once_unless_nobody},
            {"a_share_of_the_door_is_rounded_and_needs_the_door", t_a_share_of_the_door_is_rounded_and_needs_the_door},
            {"what_was_paid_replaces_a_share_also_above_the_door", t_what_was_paid_replaces_a_share_also_above_the_door},
            {"empty_places_leave_the_usual_crew", t_empty_places_leave_the_usual_crew},
            {"missing_hours_leave_the_usual_number", t_missing_hours_leave_the_usual_number},
            {"the_vat_of_a_rate_and_an_entry_stands_beside_the_sum", t_the_vat_of_a_rate_and_an_entry_stands_beside_the_sum},
            {"a_cost_that_comes_once_is_never_proposed", t_a_cost_that_comes_once_is_never_proposed})
