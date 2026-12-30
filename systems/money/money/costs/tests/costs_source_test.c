#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs/tests/costs_kit.h"

static costs_book book;
static kit_night night;

static uint32_t rated_line(uint8_t how, int64_t cents) {
    uint32_t line;
    kit_fresh(&book);
    kit_night_clear(&night);
    line = kit_book_line(&book, how);
    (void)kit_rate_said(&book, (kit_rate){.line = line, .since = KIT_NOVEMBER_THURSDAY, .days = KIT_EVERY_DAY, .cents = cents});
    return line;
}

static costs_source on_night(uint32_t line, int32_t day) {
    return kit_source(&book, &night, &(kit_spot){line, day, 0, 0});
}

static void t_a_late_rate_leaves_a_real_entry_unchanged(ctest_t *test) {
    uint32_t line = rated_line(MONEY_COSTS_PER_NIGHT, 1100);
    (void)kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_THURSDAY, .cents = 2350});
    (void)kit_rate_said(&book, (kit_rate){.line = line, .since = KIT_DECEMBER_FIRST, .days = KIT_EVERY_DAY, .cents = 9900});
    CHECK_EQ_U64(test, on_night(line, KIT_THURSDAY).from, COSTS_FROM_ENTRY);
    CHECK_EQ_I64(test, on_night(line, KIT_THURSDAY).cents, 2350);
}

static void t_two_events_have_two_sources(ctest_t *test) {
    uint32_t line = rated_line(MONEY_COSTS_PER_PERSON_EVENT, 1100);
    costs_source first;
    costs_source second;
    kit_night_event(&night, 1, 0);
    kit_night_event(&night, 2, 0);
    (void)kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_THURSDAY, .event = 1, .cents = 700});
    (void)kit_book_position(&book, line, KIT_NOVEMBER_THURSDAY, MONEY_COSTS_POSITION_IS_SET);
    kit_night_shift(&night, 2, 9, -1);
    first = kit_source(&book, &night, &(kit_spot){line, KIT_THURSDAY, 1, 0});
    second = kit_source(&book, &night, &(kit_spot){line, KIT_THURSDAY, 2, 0});
    CHECK_EQ_U64(test, first.from, COSTS_FROM_ENTRY);
    CHECK_EQ_I64(test, first.cents, 700);
    CHECK_EQ_U64(test, second.from, COSTS_FROM_SHIFTS);
    CHECK_EQ_I64(test, second.cents, 1100);
}

static void t_an_entry_takes_the_place_of_the_shift_list(ctest_t *test) {
    uint32_t line = rated_line(MONEY_COSTS_PER_PERSON_NIGHT, 1100);
    (void)kit_book_position(&book, line, KIT_NOVEMBER_THURSDAY, MONEY_COSTS_POSITION_IS_SET);
    kit_night_shift(&night, 1, 9, -1);
    kit_night_shift(&night, 2, 9, -1);
    kit_night_shift(&night, 1, 11, -1);
    CHECK_EQ_I64(test, on_night(line, KIT_THURSDAY).cents, 2200);
    CHECK_EQ_U64(test, on_night(line, KIT_THURSDAY).number, 8);
    (void)kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_THURSDAY, .cents = 500});
    CHECK_EQ_I64(test, on_night(line, KIT_THURSDAY).cents, 500);
}

static void t_an_event_moved_takes_its_entry_and_share_along(ctest_t *test) {
    uint32_t line = rated_line(MONEY_COSTS_PER_PERSON_EVENT, 1100);
    money_costs_bill_row row = kit_book_row(KIT_THURSDAY, 2, 0, 900);
    (void)kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_THURSDAY, .event = 1, .cents = 700});
    (void)kit_book_bill(&book, line, &row, 1);
    kit_night_event(&night, 1, 0);
    CHECK_EQ_I64(test, kit_source(&book, &night, &(kit_spot){line, KIT_FRIDAY, 1, 0}).cents, 700);
    CHECK_EQ_I64(test, kit_source(&book, &night, &(kit_spot){line, KIT_FRIDAY, 2, 0}).cents, 900);
}

static void t_a_newer_fact_silent_on_thursday_keeps_the_late_thursday(ctest_t *test) {
    uint32_t line = rated_line(MONEY_COSTS_PER_NIGHT, 1100);
    (void)kit_rate_said(&book, (kit_rate){.line = line, .since = KIT_DECEMBER_FIRST, .days = KIT_THURSDAY_BIT, .cents = 2350});
    (void)kit_rate_said(&book, (kit_rate){.line = line, .since = KIT_THURSDAY, .days = KIT_FRIDAY_BIT, .cents = 9900});
    (void)kit_usual(&book, line, 0, 1);
    CHECK_EQ_I64(test, on_night(line, KIT_NEXT_THURSDAY).cents, 2350);
    CHECK_EQ_I64(test, on_night(line, KIT_FRIDAY).cents, 9900);
    CHECK(test, on_night(line, KIT_FRIDAY).estimated);
}

static void t_a_first_rate_from_december_leaves_the_pay_of_november(ctest_t *test) {
    uint32_t line;
    kit_fresh(&book);
    kit_night_clear(&night);
    line = kit_book_line(&book, MONEY_COSTS_PER_PERSON_NIGHT);
    (void)kit_book_position(&book, line, KIT_NOVEMBER_THURSDAY, MONEY_COSTS_POSITION_IS_SET);
    kit_night_shift(&night, 1, 9, 2350);
    (void)kit_rate_said(&book, (kit_rate){.line = line, .since = KIT_DECEMBER_FIRST, .days = KIT_EVERY_DAY, .cents = 1100});
    CHECK_EQ_I64(test, on_night(line, KIT_NOVEMBER_THURSDAY).cents, 2350);
    CHECK_EQ_I64(test, on_night(line, KIT_THURSDAY).cents, 1100);
    CHECK_EQ_U64(test, on_night(line, KIT_THURSDAY).flags, COSTS_FLAG_PAY_DIFFERS);
}

static void t_a_shift_without_pay_and_rate_has_no_rate(ctest_t *test) {
    uint32_t line;
    kit_fresh(&book);
    kit_night_clear(&night);
    line = kit_book_line(&book, MONEY_COSTS_PER_PERSON_NIGHT);
    (void)kit_book_position(&book, line, KIT_NOVEMBER_THURSDAY, MONEY_COSTS_POSITION_IS_SET);
    kit_night_shift(&night, 1, 9, -1);
    CHECK_EQ_U64(test, on_night(line, KIT_THURSDAY).from, COSTS_FROM_UNKNOWN);
    CHECK_EQ_U64(test, on_night(line, KIT_THURSDAY).why, COSTS_WHY_NO_RATE);
}

static void t_two_payees_one_billed_and_one_in_cash(ctest_t *test) {
    uint32_t line = rated_line(MONEY_COSTS_PER_NIGHT, 1100);
    money_costs_bill_row second = kit_book_row(KIT_THURSDAY, 0, 1, 900);
    money_costs_bill_row first = kit_book_row(KIT_THURSDAY, 0, 0, 800);
    (void)kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_THURSDAY, .cents = 700});
    (void)kit_book_bill(&book, line, &second, 1);
    CHECK_EQ_I64(test, on_night(line, KIT_THURSDAY).cents, 700);
    CHECK_EQ_I64(test, kit_source(&book, &night, &(kit_spot){line, KIT_THURSDAY, 0, 1}).cents, 900);
    (void)kit_book_bill(&book, line, &first, 1);
    CHECK_EQ_U64(test, on_night(line, KIT_THURSDAY).from, COSTS_FROM_BILL);
    CHECK_EQ_I64(test, on_night(line, KIT_THURSDAY).cents, 800);
}

static void t_one_bill_may_name_another_part_each_night(ctest_t *test) {
    uint32_t line = rated_line(MONEY_COSTS_PER_NIGHT, 1100);
    money_costs_bill_row rows[2] = {kit_book_row(KIT_THURSDAY, 0, 0, 800), kit_book_row(KIT_FRIDAY, 0, 1, 900)};
    (void)kit_book_bill(&book, line, rows, 2);
    CHECK_EQ_I64(test, on_night(line, KIT_THURSDAY).cents, 800);
    CHECK_EQ_I64(test, kit_source(&book, &night, &(kit_spot){line, KIT_FRIDAY, 0, 1}).cents, 900);
    CHECK_EQ_U64(test, on_night(line, KIT_FRIDAY).why, COSTS_WHY_NOT_KNOWN);
}

static void t_only_a_second_payee_leaves_the_first_not_known(ctest_t *test) {
    uint32_t line = rated_line(MONEY_COSTS_PER_NIGHT, 1100);
    (void)kit_usual(&book, line, 0, 1);
    (void)kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_THURSDAY, .part = 1, .cents = 700});
    CHECK_EQ_U64(test, on_night(line, KIT_THURSDAY).from, COSTS_FROM_UNKNOWN);
    night.around.gone = true;
    CHECK_EQ_U64(test, on_night(line, KIT_THURSDAY).from, COSTS_FROM_NOTHING);
}

static void t_a_second_payee_of_a_once_only_or_ended_line_asks_for_nothing(ctest_t *test) {
    uint32_t line;
    money_costs_bill_row row = kit_book_row(KIT_THURSDAY, 0, 1, 900);
    kit_fresh(&book);
    kit_night_clear(&night);
    line = kit_book_line(&book, MONEY_COSTS_PER_NIGHT);
    (void)kit_book_bill(&book, line, &row, 1);
    CHECK_EQ_U64(test, on_night(line, KIT_THURSDAY).from, COSTS_FROM_NOTHING);
    CHECK_EQ_U64(test, kit_source(&book, &night, &(kit_spot){line, KIT_THURSDAY, 0, 1}).from, COSTS_FROM_BILL);
    (void)kit_rate_said(&book, (kit_rate){.line = line, .since = KIT_DECEMBER_FIRST, .state = MONEY_COSTS_RATE_IS_ENDED});
    CHECK_EQ_U64(test, on_night(line, KIT_THURSDAY).from, COSTS_FROM_NOTHING);
    CHECK_EQ_U64(test, kit_source(&book, &night, &(kit_spot){line, KIT_THURSDAY, 0, 1}).flags, COSTS_FLAG_AFTER_END);
}

static void t_an_end_for_all_series_ends_a_series_with_an_older_rate(ctest_t *test) {
    uint32_t line = rated_line(MONEY_COSTS_PER_NIGHT, 1100);
    kit_night_event(&night, 1, 5);
    (void)kit_usual(&book, line, 5, 1);
    (void)kit_rate_said(&book, (kit_rate){
        .line = line, .since = KIT_NOVEMBER_THURSDAY, .series = 5, .days = KIT_EVERY_DAY, .cents = 2350});
    CHECK_EQ_I64(test, on_night(line, KIT_THURSDAY).cents, 2350);
    (void)kit_rate_said(&book, (kit_rate){.line = line, .since = KIT_DECEMBER_FIRST, .state = MONEY_COSTS_RATE_IS_ENDED});
    CHECK_EQ_U64(test, on_night(line, KIT_THURSDAY).from, COSTS_FROM_NOTHING);
    CHECK_EQ_I64(test, on_night(line, KIT_NOVEMBER_THURSDAY).cents, 2350);
}

static void t_an_end_stops_shift_list_and_usual_crew_but_not_what_is_said(ctest_t *test) {
    uint32_t line = rated_line(MONEY_COSTS_PER_NIGHT, 1100);
    (void)kit_usual(&book, line, 0, 1);
    (void)kit_book_position(&book, line, KIT_NOVEMBER_THURSDAY, MONEY_COSTS_POSITION_IS_SET);
    kit_night_shift(&night, 1, 9, 500);
    (void)kit_rate_said(&book, (kit_rate){.line = line, .since = KIT_DECEMBER_FIRST, .state = MONEY_COSTS_RATE_IS_ENDED});
    CHECK_EQ_U64(test, on_night(line, KIT_THURSDAY).from, COSTS_FROM_NOTHING);
    (void)kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_THURSDAY, .cents = 700});
    CHECK_EQ_I64(test, on_night(line, KIT_THURSDAY).cents, 700);
    CHECK_EQ_U64(test, on_night(line, KIT_THURSDAY).flags, COSTS_FLAG_AFTER_END);
}

static void t_a_later_rate_and_the_first_of_a_month_are_told(ctest_t *test) {
    static const uint8_t every[MONEY_COSTS_ID_BYTES];
    uint32_t line = rated_line(MONEY_COSTS_PER_MONTH, 1100);
    CHECK_EQ_I64(test, costs_rate_later_than(&book, line, every, KIT_NOVEMBER_THURSDAY - 1), KIT_NOVEMBER_THURSDAY);
    CHECK_EQ_I64(test, costs_rate_later_than(&book, line, every, KIT_DECEMBER_FIRST), 0);
    CHECK(test, costs_month_start(KIT_DECEMBER_FIRST));
    CHECK(test, !costs_month_start(KIT_THURSDAY));
    CHECK_EQ_U64(test, on_night(line, KIT_DECEMBER_FIRST).from, COSTS_FROM_RATE);
}

static void t_two_series_on_a_night_take_the_larger_crew_or_say_two_rates(ctest_t *test) {
    uint32_t line = rated_line(MONEY_COSTS_PER_NIGHT, 1100);
    kit_night_event(&night, 1, 5);
    kit_night_event(&night, 2, 6);
    (void)kit_usual(&book, line, 5, 1);
    (void)kit_usual(&book, line, 6, 2);
    CHECK_EQ_I64(test, on_night(line, KIT_THURSDAY).cents, 2200);
    (void)kit_rate_said(&book, (kit_rate){.line = line, .since = KIT_DECEMBER_FIRST, .series = 6, .days = KIT_EVERY_DAY, .cents = 2350});
    CHECK_EQ_U64(test, on_night(line, KIT_THURSDAY).why, COSTS_WHY_TWO_RATES);
}

static void t_a_gone_night_counts_what_is_real_and_no_estimate(ctest_t *test) {
    uint32_t line = rated_line(MONEY_COSTS_PER_NIGHT, 1100);
    (void)kit_entry_said(&book, (kit_entry){
        .line = line, .day = KIT_THURSDAY, .state = MONEY_COSTS_ENTRY_ESTIMATED, .cents = 700});
    (void)kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_FRIDAY, .cents = 800});
    (void)kit_book_position(&book, line, KIT_NOVEMBER_THURSDAY, MONEY_COSTS_POSITION_IS_SET);
    kit_night_shift(&night, 1, 9, -1);
    night.around.gone = true;
    CHECK(test, !on_night(line, KIT_THURSDAY).counted);
    CHECK(test, on_night(line, KIT_FRIDAY).counted);
    CHECK_EQ_U64(test, on_night(line, KIT_SATURDAY).from, COSTS_FROM_SHIFTS);
    CHECK(test, !on_night(line, KIT_SATURDAY).counted);
}

static void t_taken_back_and_replaced_entries_do_not_return(ctest_t *test) {
    uint32_t line = rated_line(MONEY_COSTS_PER_NIGHT, 1100);
    uint32_t first = kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_THURSDAY, .cents = 700});
    uint32_t second = kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_FRIDAY, .replaces = first, .cents = 800});
    CHECK_EQ_U64(test, on_night(line, KIT_THURSDAY).from, COSTS_FROM_RATE);
    (void)kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_FRIDAY, .replaces = second,
                                      .state = MONEY_COSTS_ENTRY_TAKEN_BACK});
    CHECK_EQ_U64(test, on_night(line, KIT_FRIDAY).from, COSTS_FROM_RATE);
}

static void t_a_withdrawn_bill_gives_way_to_the_next_source(ctest_t *test) {
    uint32_t line = rated_line(MONEY_COSTS_PER_NIGHT, 1100);
    money_costs_bill_row credit = kit_book_row(KIT_THURSDAY, 0, 0, -900);
    uint32_t bill;
    (void)kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_THURSDAY, .cents = 700});
    bill = kit_book_bill(&book, line, &credit, 1);
    CHECK_EQ_I64(test, on_night(line, KIT_THURSDAY).cents, -900);
    kit_withdraw(&book, line, bill);
    CHECK_EQ_I64(test, on_night(line, KIT_THURSDAY).cents, 700);
}

static void t_covered_twice_and_billed_sums_are_told(ctest_t *test) {
    uint32_t line = rated_line(MONEY_COSTS_PER_NIGHT, 1100);
    money_costs_bill_row rows[2] = {kit_book_row(KIT_THURSDAY, 0, 0, 800), kit_book_row(KIT_THURSDAY, 0, 0, 100)};
    uint32_t invoice;
    CHECK_EQ_U64(test, costs_bill_twice(rows, 2), 1);
    invoice = kit_book_bill(&book, line, rows, 1);
    CHECK_EQ_U64(test, costs_bill_covered(&book, line, rows, 1), 0);
    CHECK(test, costs_bill_has_invoice(&book, line, invoice));
    CHECK_EQ_I64(test, costs_invoice_billed(&book, invoice), 800);
    CHECK(test, costs_invoice_holds(&book, invoice, 900, 100));
    CHECK(test, !costs_invoice_holds(&book, invoice, 900, 101));
}

static void t_a_position_belongs_to_one_line(ctest_t *test) {
    uint32_t line = rated_line(MONEY_COSTS_PER_NIGHT, 1100);
    uint32_t other = kit_book_line(&book, MONEY_COSTS_PER_NIGHT);
    CHECK_EQ_U64(test, costs_position_owner(&book, KIT_POSITION, KIT_THURSDAY), 0);
    (void)kit_book_position(&book, line, KIT_THURSDAY, MONEY_COSTS_POSITION_IS_SET);
    CHECK_EQ_U64(test, costs_position_taken(&book, other, KIT_POSITION, KIT_NOVEMBER_THURSDAY), line);
    CHECK_EQ_U64(test, costs_position_taken(&book, line, KIT_POSITION, KIT_NOVEMBER_THURSDAY), 0);
    (void)kit_book_position(&book, line, KIT_NEXT_THURSDAY, MONEY_COSTS_POSITION_IS_ENDED);
    CHECK_EQ_U64(test, costs_position_taken(&book, other, KIT_POSITION, KIT_NEXT_THURSDAY), 0);
}

CTEST_SUITE("costs_source",
            {"a_late_rate_leaves_a_real_entry_unchanged", t_a_late_rate_leaves_a_real_entry_unchanged},
            {"two_events_have_two_sources", t_two_events_have_two_sources},
            {"an_entry_takes_the_place_of_the_shift_list", t_an_entry_takes_the_place_of_the_shift_list},
            {"an_event_moved_takes_its_entry_and_share_along", t_an_event_moved_takes_its_entry_and_share_along},
            {"a_newer_fact_silent_on_thursday_keeps_the_late_thursday", t_a_newer_fact_silent_on_thursday_keeps_the_late_thursday},
            {"a_first_rate_from_december_leaves_the_pay_of_november", t_a_first_rate_from_december_leaves_the_pay_of_november},
            {"a_shift_without_pay_and_rate_has_no_rate", t_a_shift_without_pay_and_rate_has_no_rate},
            {"two_payees_one_billed_and_one_in_cash", t_two_payees_one_billed_and_one_in_cash},
            {"one_bill_may_name_another_part_each_night", t_one_bill_may_name_another_part_each_night},
            {"only_a_second_payee_leaves_the_first_not_known", t_only_a_second_payee_leaves_the_first_not_known},
            {"a_second_payee_of_a_once_only_or_ended_line_asks_for_nothing",
             t_a_second_payee_of_a_once_only_or_ended_line_asks_for_nothing},
            {"an_end_for_all_series_ends_a_series_with_an_older_rate", t_an_end_for_all_series_ends_a_series_with_an_older_rate},
            {"an_end_stops_shift_list_and_usual_crew_but_not_what_is_said",
             t_an_end_stops_shift_list_and_usual_crew_but_not_what_is_said},
            {"a_later_rate_and_the_first_of_a_month_are_told", t_a_later_rate_and_the_first_of_a_month_are_told},
            {"two_series_on_a_night_take_the_larger_crew_or_say_two_rates",
             t_two_series_on_a_night_take_the_larger_crew_or_say_two_rates},
            {"a_gone_night_counts_what_is_real_and_no_estimate", t_a_gone_night_counts_what_is_real_and_no_estimate},
            {"taken_back_and_replaced_entries_do_not_return", t_taken_back_and_replaced_entries_do_not_return},
            {"a_withdrawn_bill_gives_way_to_the_next_source", t_a_withdrawn_bill_gives_way_to_the_next_source},
            {"covered_twice_and_billed_sums_are_told", t_covered_twice_and_billed_sums_are_told},
            {"a_position_belongs_to_one_line", t_a_position_belongs_to_one_line})
