#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs/tests/costs_kit.h"

static costs_book book;
static costs_book again;

static uint32_t one_line(void) {
    kit_fresh(&book);
    return kit_line(&book, MONEY_COSTS_PER_NIGHT);
}

static void t_a_number_not_above_the_last_and_an_unknown_line_change_nothing(ctest_t *test) {
    uint32_t line = one_line();
    money_costs_position_set said = {.fact = 1, .line = line, .since_day = KIT_THURSDAY, .state = MONEY_COSTS_POSITION_IS_SET};
    costs_book_on_position_set(&book, &kit_head, &said);
    said = (money_costs_position_set){.fact = 2, .line = line + 1, .since_day = KIT_THURSDAY, .state = MONEY_COSTS_POSITION_IS_SET};
    costs_book_on_position_set(&book, &kit_head, &said);
    CHECK_EQ_U64(test, book.n_positions, 0);
    CHECK_EQ_U64(test, book.last_fact, 1);
    CHECK_EQ_U64(test, book.n_refused, 2);
}

static void t_the_forty_ninth_line_is_refused(ctest_t *test) {
    one_line();
    for (uint32_t index = 1; index < COSTS_LINES_CAP; index++) kit_line(&book, MONEY_COSTS_PER_NIGHT);
    CHECK_EQ_U64(test, book.n_refused, 0);
    kit_line(&book, MONEY_COSTS_PER_NIGHT);
    CHECK_EQ_U64(test, book.n_lines, COSTS_LINES_CAP);
    CHECK_EQ_U64(test, book.n_refused, 1);
}

static void t_a_name_that_does_not_fit_its_length_is_refused(ctest_t *test) {
    uint32_t line = one_line();
    money_costs_line_renamed said = {.fact = 2, .line = line, .name_bytes = 3};
    costs_book_on_line_renamed(&book, &kit_head, &said, (ev_bytes){.bytes = (const unsigned char *)"Lamp", .len = 4});
    CHECK_EQ_U64(test, book.line[0].name_bytes, 11);
    said.name_bytes = 4;
    costs_book_on_line_renamed(&book, &kit_head, &said, (ev_bytes){.bytes = (const unsigned char *)"Lamp", .len = 4});
    CHECK_EQ_U64(test, book.line[0].name_bytes, 4);
    CHECK_EQ_U64(test, book.line[0].fact, 2);
}

static void t_bytes_behind_the_reason_of_a_bill_refuse_it(ctest_t *test) {
    uint32_t line = one_line();
    money_costs_bill_row row = kit_row(KIT_THURSDAY, 0, 0, 800);
    money_costs_bill_set said = {.fact = 2, .line = line, .net_cents = 800, .count = 1, .reason_bytes = 2, .reason = "ok!"};
    ev_bytes rows = {.bytes = (const unsigned char *)&row, .len = sizeof row};
    costs_book_on_bill_set(&book, &kit_head, &said, rows);
    CHECK_EQ_U64(test, book.n_bills, 0);
    said.reason[2] = 0;
    costs_book_on_bill_set(&book, &kit_head, &said, rows);
    CHECK_EQ_U64(test, book.n_bills, 1);
}

static void t_a_bill_with_rows_that_do_not_fit_is_refused(ctest_t *test) {
    uint32_t line = one_line();
    money_costs_bill_row row = kit_row(KIT_THURSDAY, 0, 0, 800);
    money_costs_bill_set said = {.fact = 2, .line = line, .net_cents = 800, .count = 2};
    ev_bytes rows = {.bytes = (const unsigned char *)&row, .len = sizeof row};
    costs_book_on_bill_set(&book, &kit_head, &said, rows);
    said.count = 0;
    rows.len = 0;
    costs_book_on_bill_set(&book, &kit_head, &said, rows);
    CHECK_EQ_U64(test, book.n_bills, 0);
    CHECK_EQ_U64(test, book.n_refused, 2);
}

static void t_extreme_stored_figures_change_nothing(ctest_t *test) {
    uint32_t line = one_line();
    money_costs_rate_set rate = {.fact = 2, .line = line, .since_day = KIT_THURSDAY, .state = MONEY_COSTS_RATE_IS_SET};
    money_costs_entry_set entry = {
        .fact = 2, .line = line, .day = KIT_THURSDAY, .amount_cents = INT64_MIN, .state = MONEY_COSTS_ENTRY_REAL};
    rate.amounts[3] = INT64_MAX;
    costs_book_on_rate_set(&book, &kit_head, &rate, (ev_bytes){0});
    costs_book_on_entry_set(&book, &kit_head, &entry, (ev_bytes){0});
    CHECK_EQ_U64(test, book.n_rates + book.n_entries, 0);
    CHECK_EQ_U64(test, book.last_fact, 1);
}

static void fill(costs_book *into) {
    money_costs_bill_row row = kit_row(KIT_THURSDAY, 0, 0, 800);
    uint32_t line;
    uint32_t bill;
    kit_fresh(into);
    line = kit_line(into, MONEY_COSTS_PER_NIGHT);
    kit_rate_said(into, (kit_rate){.line = line, .since = KIT_THURSDAY, .days = KIT_EVERY_DAY, .cents = 1100});
    kit_position(into, line, KIT_THURSDAY, MONEY_COSTS_POSITION_IS_SET);
    kit_usual(into, line, 0, 1);
    kit_entry_said(into, (kit_entry){.line = line, .day = KIT_FRIDAY, .cents = 700});
    bill = kit_bill(into, line, &row, 1);
    kit_withdraw(into, line, bill);
    kit_withdraw(into, line, bill);
}

static void t_the_same_facts_give_the_same_state(ctest_t *test) {
    fill(&book);
    fill(&again);
    CHECK_EQ_U64(test, book.n_refused, 1);
    CHECK(test, memcmp(&book, &again, sizeof book) == 0);
}

static void t_the_module_folds_eight_kinds_and_emits_nothing(ctest_t *test) {
    CHECK_EQ_U64(test, costs_module.handler_count, 0);
    CHECK_EQ_U64(test, costs_module.selector_count, 1);
    CHECK_EQ_U64(test, costs_module.selectors[0].fold_count, 8);
    CHECK_EQ_U64(test, costs_module.state_bytes, sizeof(costs_state));
}

CTEST_SUITE("costs_fold",
            {"a_number_not_above_the_last_and_an_unknown_line_change_nothing",
             t_a_number_not_above_the_last_and_an_unknown_line_change_nothing},
            {"the_forty_ninth_line_is_refused", t_the_forty_ninth_line_is_refused},
            {"a_name_that_does_not_fit_its_length_is_refused", t_a_name_that_does_not_fit_its_length_is_refused},
            {"bytes_behind_the_reason_of_a_bill_refuse_it", t_bytes_behind_the_reason_of_a_bill_refuse_it},
            {"a_bill_with_rows_that_do_not_fit_is_refused", t_a_bill_with_rows_that_do_not_fit_is_refused},
            {"extreme_stored_figures_change_nothing", t_extreme_stored_figures_change_nothing},
            {"the_same_facts_give_the_same_state", t_the_same_facts_give_the_same_state},
            {"the_module_folds_eight_kinds_and_emits_nothing", t_the_module_folds_eight_kinds_and_emits_nothing})
