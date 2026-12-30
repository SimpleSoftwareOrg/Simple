#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs/tests/costs_kit.h"

static costs_book book;
static costs_picked picked;
static kit_night night;

static uint32_t new_line(uint8_t how) {
    kit_fresh(&book);
    kit_night_clear(&night);
    return kit_book_line(&book, how);
}

static void rate(uint32_t line, uint8_t series, int32_t since, int64_t cents) {
    (void)kit_rate_said(&book, (kit_rate){.line = line, .series = series, .since = since, .days = KIT_EVERY_DAY, .cents = cents});
}

static void end_from(uint32_t line, int32_t since) {
    (void)kit_rate_said(&book, (kit_rate){.line = line, .since = since, .state = MONEY_COSTS_RATE_IS_ENDED});
}

static costs_source source_on(uint32_t line, int32_t day) {
    return kit_source(&book, &night, &(kit_spot){line, day, 0, 0});
}

static void t_an_end_cuts_the_rate_of_a_kind_for_good(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_NIGHT);
    rate(line, 5, KIT_NOVEMBER_THURSDAY, 5000);
    end_from(line, KIT_DECEMBER_FIRST);
    kit_night_event(&night, 1, 5);
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).from, COSTS_FROM_NOTHING);
    rate(line, 0, KIT_FRIDAY, 6000);
    CHECK_EQ_I64(test, source_on(line, KIT_FRIDAY).cents, 6000);
    rate(line, 5, KIT_SATURDAY, 7000);
    CHECK_EQ_I64(test, source_on(line, KIT_SATURDAY).cents, 7000);
    CHECK_EQ_I64(test, source_on(line, KIT_FRIDAY).cents, 6000);
}

static void t_nobody_of_one_kind_and_nothing_said_of_another_count_once(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_NIGHT);
    rate(line, 0, KIT_NOVEMBER_THURSDAY, 4000);
    kit_night_event(&night, 1, 5);
    kit_night_event(&night, 2, 6);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 4000);
    (void)kit_usual(&book, line, 5, 0);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 4000);
    CHECK(test, source_on(line, KIT_THURSDAY).estimated);
    (void)kit_usual(&book, line, 6, 0);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 0);
}

static void t_a_kind_with_nobody_needs_no_rate(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_PERSON_NIGHT);
    rate(line, 6, KIT_NOVEMBER_THURSDAY, 4000);
    (void)kit_usual(&book, line, 5, 0);
    (void)kit_usual(&book, line, 6, 2);
    kit_night_event(&night, 1, 5);
    kit_night_event(&night, 2, 6);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 8000);
}

static void t_a_rate_silent_on_a_weekday_leaves_the_written_pay(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_PERSON_NIGHT);
    (void)kit_book_position(&book, line, KIT_NOVEMBER_THURSDAY, MONEY_COSTS_POSITION_IS_SET);
    kit_night_event(&night, 1, 5);
    kit_night_shift(&night, 1, 9, 3000);
    CHECK_EQ_I64(test, source_on(line, KIT_FRIDAY).cents, 3000);
    (void)kit_rate_said(&book, (kit_rate){.line = line, .since = KIT_NOVEMBER_THURSDAY, .days = KIT_THURSDAY_BIT, .cents = 4000});
    CHECK_EQ_I64(test, source_on(line, KIT_FRIDAY).cents, 3000);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 4000);
}

static void t_a_position_of_an_ended_line_belongs_to_nobody(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_PERSON_NIGHT);
    (void)kit_book_position(&book, line, KIT_NOVEMBER_THURSDAY, MONEY_COSTS_POSITION_IS_SET);
    end_from(line, KIT_FRIDAY);
    CHECK_EQ_U64(test, costs_position_owner(&book, KIT_POSITION, KIT_THURSDAY), line);
    CHECK_EQ_U64(test, costs_position_owner(&book, KIT_POSITION, KIT_FRIDAY), 0);
}

static void t_hours_missing_and_no_rate_leave_the_written_pay(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_HOUR);
    (void)kit_book_position(&book, line, KIT_NOVEMBER_THURSDAY, MONEY_COSTS_POSITION_IS_SET);
    kit_night_shift(&night, 1, 9, 3000);
    night.shifts[0].quarters = 0;
    CHECK_EQ_U64(test, source_on(line, KIT_FRIDAY).from, COSTS_FROM_SHIFTS);
    CHECK_EQ_I64(test, source_on(line, KIT_FRIDAY).cents, 3000);
}

static void t_a_credit_note_of_a_withdrawn_bill_is_named(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_NIGHT);
    money_costs_bill_row row = kit_book_row(KIT_THURSDAY, 0, 0, 900);
    money_costs_bill_row back = kit_book_row(KIT_THURSDAY, 0, 1, -100);
    uint32_t bill = kit_book_bill(&book, line, &row, 1);
    (void)kit_book_bill(&book, line, &back, 1);
    book.bill[book.n_bills - 1].said.credits = bill;
    CHECK_EQ_U64(test, kit_source(&book, &night, &(kit_spot){line, KIT_THURSDAY, 0, 1}).flags, 0);
    kit_withdraw(&book, line, bill);
    CHECK_EQ_U64(test, kit_source(&book, &night, &(kit_spot){line, KIT_THURSDAY, 0, 1}).flags, COSTS_FLAG_CREDIT_LOOSE);
}

static void t_the_crew_of_a_kind_goes_before_the_one_for_all(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_PERSON_NIGHT);
    money_costs_usual_set gone;
    uint32_t own;
    rate(line, 0, KIT_NOVEMBER_THURSDAY, 1000);
    (void)kit_usual(&book, line, 0, 4);
    own = kit_usual_on(&book, line, &(kit_crew){5, KIT_FRIDAY_BIT, 2});
    kit_night_event(&night, 1, 5);
    CHECK_EQ_I64(test, source_on(line, KIT_FRIDAY).cents, 2000);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 4000);
    gone = (money_costs_usual_set){.fact = book.last_fact + 1, .line = line, .since_day = KIT_NOVEMBER_THURSDAY,
                                   .days = KIT_EVERY_DAY, .state = MONEY_COSTS_USUAL_IS_WITHDRAWN, .replaces = own};
    memset(gone.series, 5, sizeof gone.series);
    costs_book_on_usual_set(&book, &kit_head, &gone);
    CHECK_EQ_I64(test, source_on(line, KIT_FRIDAY).cents, 4000);
}

static void t_a_picked_range_answers_like_the_whole_book(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_NIGHT);
    money_costs_bill_row row = kit_book_row(KIT_FRIDAY, 0, 0, 900);
    uint32_t first;
    rate(line, 0, KIT_NOVEMBER_THURSDAY, 1100);
    first = kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_THURSDAY, .cents = 700});
    (void)kit_entry_said(&book, (kit_entry){.line = line, .day = KIT_THURSDAY, .replaces = first, .cents = 800});
    (void)kit_book_bill(&book, line, &row, 1);
    costs_pick(&book, KIT_THURSDAY, KIT_FRIDAY, &picked);
    night.around.picked = &picked;
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 800);
    CHECK_EQ_I64(test, source_on(line, KIT_FRIDAY).cents, 900);
    CHECK_EQ_U64(test, picked.entry_from[line + 1] - picked.entry_from[line], 1);
    costs_pick(&book, KIT_SATURDAY, KIT_SATURDAY, &picked);
    CHECK_EQ_U64(test, picked.entry_from[line + 1] - picked.entry_from[line], 0);
    CHECK_EQ_U64(test, picked.bill_from[line + 1] - picked.bill_from[line], 0);
}

static void t_a_kind_rate_dated_before_an_end_is_cut_though_stored_later(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_NIGHT);
    end_from(line, KIT_DECEMBER_FIRST);
    rate(line, 5, KIT_NOVEMBER_THURSDAY, 5000);
    rate(line, 0, KIT_FRIDAY, 6000);
    kit_night_event(&night, 1, 5);
    CHECK_EQ_I64(test, source_on(line, KIT_FRIDAY).cents, 6000);
    CHECK_EQ_U64(test, source_on(line, KIT_THURSDAY).from, COSTS_FROM_NOTHING);
    CHECK_EQ_I64(test, source_on(line, KIT_NOVEMBER_THURSDAY).cents, 5000);
}

static void t_a_kind_rate_dated_on_an_end_and_stored_after_it_speaks(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_NIGHT);
    end_from(line, KIT_DECEMBER_FIRST);
    rate(line, 5, KIT_DECEMBER_FIRST, 5000);
    kit_night_event(&night, 1, 5);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 5000);
}

static void t_two_ends_stored_in_the_wrong_order_go_by_their_days(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_NIGHT);
    rate(line, 5, KIT_THURSDAY, 5000);
    end_from(line, KIT_FRIDAY);
    end_from(line, KIT_DECEMBER_FIRST);
    kit_night_event(&night, 1, 5);
    CHECK_EQ_I64(test, source_on(line, KIT_THURSDAY).cents, 5000);
    CHECK_EQ_U64(test, source_on(line, KIT_FRIDAY).from, COSTS_FROM_NOTHING);
    CHECK_EQ_U64(test, source_on(line, KIT_SATURDAY).from, COSTS_FROM_NOTHING);
}

static void t_a_position_two_lines_claim_names_neither(ctest_t *test) {
    uint32_t line = new_line(MONEY_COSTS_PER_PERSON_NIGHT);
    uint32_t other = kit_book_line(&book, MONEY_COSTS_PER_PERSON_NIGHT);
    (void)kit_book_position(&book, line, KIT_NOVEMBER_THURSDAY, MONEY_COSTS_POSITION_IS_SET);
    end_from(line, KIT_DECEMBER_FIRST);
    (void)kit_book_position(&book, other, KIT_DECEMBER_FIRST, MONEY_COSTS_POSITION_IS_SET);
    CHECK_EQ_U64(test, costs_position_owner(&book, KIT_POSITION, KIT_FRIDAY), other);
    rate(line, 0, KIT_SATURDAY, 4000);
    CHECK_EQ_U64(test, costs_position_owner(&book, KIT_POSITION, KIT_SATURDAY), 0);
    CHECK(test, !costs_position_holds(&book, line, KIT_POSITION, KIT_SATURDAY));
    CHECK(test, !costs_position_holds(&book, other, KIT_POSITION, KIT_SATURDAY));
    CHECK_EQ_U64(test, costs_position_taken(&book, line, KIT_POSITION, KIT_SATURDAY), other);
}

CTEST_SUITE("costs_reading",
            {"an_end_cuts_the_rate_of_a_kind_for_good", t_an_end_cuts_the_rate_of_a_kind_for_good},
            {"a_kind_rate_dated_before_an_end_is_cut_though_stored_later",
             t_a_kind_rate_dated_before_an_end_is_cut_though_stored_later},
            {"a_kind_rate_dated_on_an_end_and_stored_after_it_speaks",
             t_a_kind_rate_dated_on_an_end_and_stored_after_it_speaks},
            {"two_ends_stored_in_the_wrong_order_go_by_their_days", t_two_ends_stored_in_the_wrong_order_go_by_their_days},
            {"a_position_two_lines_claim_names_neither", t_a_position_two_lines_claim_names_neither},
            {"nobody_of_one_kind_and_nothing_said_of_another_count_once",
             t_nobody_of_one_kind_and_nothing_said_of_another_count_once},
            {"a_kind_with_nobody_needs_no_rate", t_a_kind_with_nobody_needs_no_rate},
            {"a_rate_silent_on_a_weekday_leaves_the_written_pay", t_a_rate_silent_on_a_weekday_leaves_the_written_pay},
            {"a_position_of_an_ended_line_belongs_to_nobody", t_a_position_of_an_ended_line_belongs_to_nobody},
            {"hours_missing_and_no_rate_leave_the_written_pay", t_hours_missing_and_no_rate_leave_the_written_pay},
            {"a_credit_note_of_a_withdrawn_bill_is_named", t_a_credit_note_of_a_withdrawn_bill_is_named},
            {"the_crew_of_a_kind_goes_before_the_one_for_all", t_the_crew_of_a_kind_goes_before_the_one_for_all},
            {"a_picked_range_answers_like_the_whole_book", t_a_picked_range_answers_like_the_whole_book})
