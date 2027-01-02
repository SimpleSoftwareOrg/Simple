#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_night/tests/costs_night_kit.h"

static costs_picked picked;
static costs_night_scratch scratch;

static void mark_day(int32_t day, uint8_t state) {
    kit_book.days[0] = (uint16_t)((uint32_t)(day - MONEY_COSTS_DAYS_FIRST) * 2u +
                                  (state == MONEY_COSTS_DAY_IS_NIGHT ? 1u : 0u));
    kit_book.n_days = state == 0 ? 0 : 1;
}

static costs_night_input input_for(int32_t day, bool with_picked) {
    if (with_picked) costs_night_pick(&kit_book, day, &picked);
    return (costs_night_input){.book = &kit_book, .venue = &kit_venue, .sales = &kit_sales_state,
                               .picked = with_picked ? &picked : NULL, .day = day};
}

typedef struct took_case {
    bool live_event;
    bool cancelled_event;
    bool has_sales;
    uint8_t said;
    bool wanted;
} took_case;

static bool check_took_case(const took_case *row) {
    costs_night_input input;
    costs_night_kit_reset();
    if (row->live_event) kit_event(1, KIT_DAY, 1);
    if (row->cancelled_event) {
        kit_event(2, KIT_DAY, 1);
        kit_cancel(2);
    }
    if (row->has_sales) kit_sales(KIT_DAY, 1600, 0, 0);
    if (row->said != 0) mark_day(KIT_DAY, row->said);
    input = input_for(KIT_DAY, true);
    costs_night_gather(&input, &scratch);
    return costs_night_took_place(&input, &scratch) == row->wanted;
}

static void t_took_place_follows_the_rule_table(ctest_t *test) {
    static const took_case cases[] = {
        {true, false, false, 0, true},
        {true, false, true, MONEY_COSTS_DAY_IS_TILL, true},
        {true, true, false, MONEY_COSTS_DAY_IS_TILL, true},
        {false, true, false, 0, false},
        {false, true, true, 0, false},
        {false, true, true, MONEY_COSTS_DAY_IS_NIGHT, false},
        {false, false, false, 0, false},
        {false, false, false, MONEY_COSTS_DAY_IS_NIGHT, false},
        {false, false, true, 0, true},
        {false, false, true, MONEY_COSTS_DAY_IS_TILL, false},
        {false, false, true, MONEY_COSTS_DAY_IS_NIGHT, true},
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        CHECK(test, check_took_case(&cases[index]));
    }
}

static void t_day_open_requires_sales_no_event_no_shift_no_answer(ctest_t *test) {
    costs_night_input input;
    costs_night_kit_reset();
    input = input_for(KIT_DAY, true);
    costs_night_gather(&input, &scratch);
    CHECK(test, !costs_night_day_open(&input, &scratch));
    kit_sales(KIT_DAY, 1600, 0, 0);
    CHECK(test, costs_night_day_open(&input, &scratch));
    mark_day(KIT_DAY, MONEY_COSTS_DAY_IS_TILL);
    CHECK(test, !costs_night_day_open(&input, &scratch));
    mark_day(KIT_DAY, MONEY_COSTS_DAY_IS_NIGHT);
    CHECK(test, !costs_night_day_open(&input, &scratch));
    mark_day(KIT_DAY, 0);
    kit_event(1, KIT_DAY, 1);
    kit_cancel(1);
    costs_night_gather(&input, &scratch);
    CHECK(test, !costs_night_day_open(&input, &scratch));
}

static void t_day_open_checks_shifts_entries_and_bills(ctest_t *test) {
    uint32_t line;
    uint32_t entry_fact;
    uint32_t bill_fact;
    costs_night_input input;
    costs_night_kit_reset();
    line = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    kit_sales(KIT_DAY, 1600, 0, 0);
    input = input_for(KIT_DAY, true);
    costs_night_gather(&input, &scratch);
    scratch.n_shifts = 1;
    scratch.shifts[0].person = 9;
    CHECK(test, !costs_night_day_open(&input, &scratch));
    kit_salaried(9);
    CHECK(test, costs_night_day_open(&input, &scratch));
    scratch.n_shifts = 0;
    entry_fact = kit_entry((kit_said){line, KIT_DAY, 0, 0, MONEY_COSTS_ENTRY_REAL, 500});
    input = input_for(KIT_DAY, true);
    CHECK(test, !costs_night_day_open(&input, &scratch));
    (void)kit_entry((kit_said){line, KIT_DAY, 0, 0, MONEY_COSTS_ENTRY_TAKEN_BACK, 0});
    kit_book.entry[kit_book.n_entries - 1].said.replaces = entry_fact;
    input = input_for(KIT_DAY, true);
    CHECK(test, costs_night_day_open(&input, &scratch));
    bill_fact = kit_bill((kit_said){line, KIT_DAY, 0, 0, 0, 900});
    input = input_for(KIT_DAY, true);
    CHECK(test, !costs_night_day_open(&input, &scratch));
    CHECK(test, bill_fact != 0);
    kit_book.bill[0].withdrawn_by = kit_book.last_fact + 1;
    input = input_for(KIT_DAY, true);
    CHECK(test, costs_night_day_open(&input, &scratch));
}

static void t_a_monthly_cost_dated_the_same_day_leaves_it_open(ctest_t *test) {
    uint32_t rent;
    costs_night_input input;
    costs_night_kit_reset();
    rent = costs_night_kit_line(MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST);
    kit_sales(KIT_DAY, 1600, 0, 0);
    (void)kit_entry((kit_said){rent, KIT_DAY, 0, 0, MONEY_COSTS_ENTRY_REAL, 90000});
    (void)kit_bill((kit_said){rent, KIT_DAY, 0, 0, 0, 90000});
    input = input_for(KIT_DAY, true);
    costs_night_gather(&input, &scratch);
    CHECK(test, costs_night_day_open(&input, &scratch));
}

static bool open_after_entry(uint8_t result) {
    uint32_t line;
    costs_night_input input;
    costs_night_kit_reset();
    line = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, result);
    kit_sales(KIT_DAY, 1600, 0, 0);
    (void)kit_entry((kit_said){line, KIT_DAY, 0, 0, MONEY_COSTS_ENTRY_REAL, 90000});
    input = input_for(KIT_DAY, true);
    costs_night_gather(&input, &scratch);
    return costs_night_day_open(&input, &scratch);
}

static void t_a_purchase_on_the_day_leaves_it_open(ctest_t *test) {
    CHECK(test, open_after_entry(MONEY_COSTS_IS_INVESTMENT) && open_after_entry(MONEY_COSTS_IS_ONCE));
    CHECK(test, !open_after_entry(MONEY_COSTS_IS_COST));
}

CTEST_SUITE("costs_night_day",
            {"took_place_follows_the_rule_table", t_took_place_follows_the_rule_table},
            {"day_open_requires_sales_no_event_no_shift_no_answer", t_day_open_requires_sales_no_event_no_shift_no_answer},
            {"day_open_checks_shifts_entries_and_bills", t_day_open_checks_shifts_entries_and_bills},
            {"a_purchase_on_the_day_leaves_it_open", t_a_purchase_on_the_day_leaves_it_open},
            {"a_monthly_cost_dated_the_same_day_leaves_it_open", t_a_monthly_cost_dated_the_same_day_leaves_it_open})
