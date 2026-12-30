#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_night/tests/costs_night_kit.h"

static void twelve_lines(void) {
    uint32_t line[12];
    static const uint8_t how[12] = {
        MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_PER_HOUR, MONEY_COSTS_PER_NIGHT,
        MONEY_COSTS_PER_MONTH, MONEY_COSTS_SHARE_OF_DOOR, MONEY_COSTS_PER_NIGHT, MONEY_COSTS_PER_NIGHT,
        MONEY_COSTS_PER_NIGHT, MONEY_COSTS_PER_NIGHT, MONEY_COSTS_PER_NIGHT, MONEY_COSTS_PER_NIGHT};
    for (uint32_t index = 0; index < 12; index++) {
        uint8_t result = index == 9 ? MONEY_COSTS_IS_ONCE : MONEY_COSTS_IS_COST;
        if (index == 10) result = MONEY_COSTS_IS_SET_ASIDE;
        if (index == 11) result = MONEY_COSTS_IS_INVESTMENT;
        line[index] = costs_night_kit_line(how[index], result);
    }
    (void)kit_rate(line[0], 5000, 0);
    (void)kit_position(line[0], KIT_BAR);
    (void)kit_rate(line[1], 4000, 0);
    (void)kit_position(line[1], KIT_DOORMAN);
    (void)kit_rate(line[2], 800, 0);
    (void)kit_position(line[2], KIT_CLEANER);
    (void)kit_rate(line[3], 2500, 0);
    (void)kit_rate(line[4], 100000, 0);
    (void)kit_rate(line[5], 1000, 0);
    (void)kit_rate(line[6], 1200, 2000);
    (void)kit_entry((kit_said){line[7], KIT_DAY, 0, 0, MONEY_COSTS_ENTRY_REAL, 3000});
    (void)kit_bill((kit_said){line[8], KIT_DAY, 0, 0, 0, 4500});
    (void)kit_entry((kit_said){line[9], KIT_DAY, 0, 0, MONEY_COSTS_ENTRY_REAL, 700});
    (void)kit_rate(line[10], 300, 0);
    (void)kit_entry((kit_said){line[11], KIT_DAY, 0, 0, MONEY_COSTS_ENTRY_REAL, 99000});
}

static void full_night(void) {
    costs_night_kit_reset();
    twelve_lines();
    kit_event(1, KIT_DAY, 1);
    kit_event(2, KIT_DAY, 2);
    kit_shift(1, KIT_BAR, 1, 5000);
    kit_shift(1, KIT_BAR, 2, 5000);
    kit_shift(1, KIT_DOORMAN, 3, 4000);
    kit_shift(1, KIT_CLEANER, 5, 4800);
    kit_shift(2, KIT_BAR, 1, 5000);
    kit_shift(2, KIT_DOORMAN, 4, 4000);
    kit_shift(2, KIT_CLEANER, 6, 4800);
    (void)kit_vat(900, 1000, MONEY_COSTS_INCOME_BAR | MONEY_COSTS_INCOME_DOOR);
    kit_sales(KIT_DAY, 109000, 22000, 0);
}

static void t_twelve_lines_add_up(ctest_t *test) {
    static const int64_t cents[11] = {10000, 8000, 9600, 2500, 2000, 1000, 3000, 4500, 700, 300, 99000};
    static const uint32_t lines[11] = {1, 2, 3, 4, 6, 7, 8, 9, 10, 11, 12};
    const costs_night *night;
    full_night();
    night = kit_reckon(KIT_DAY);
    CHECK_EQ_U64(test, night->n_rows, 11);
    for (uint32_t index = 0; index < 11; index++) {
        CHECK_EQ_U64(test, night->row[index].line, lines[index]);
        CHECK_EQ_I64(test, night->row[index].cents, cents[index]);
        CHECK(test, night->row[index].known);
    }
    CHECK_EQ_U64(test, costs_night_kit_row(night, 1)->number, 8);
    CHECK_EQ_U64(test, costs_night_kit_row(night, 2)->number, 8);
    CHECK_EQ_U64(test, costs_night_kit_row(night, 2)->places, 2);
    CHECK_EQ_U64(test, costs_night_kit_row(night, 3)->number, 48);
    CHECK_EQ_I64(test, costs_night_kit_row(night, 7)->vat_cents, 200);
    CHECK_EQ_U64(test, costs_night_kit_row(night, 1)->from, COSTS_FROM_SHIFTS);
    CHECK(test, costs_night_kit_row(night, 4)->estimated);
    CHECK(test, !costs_night_kit_row(night, 8)->estimated);
    CHECK(test, costs_night_kit_row(night, 12)->below);
    CHECK_EQ_I64(test, night->cost_cents, 41600);
    CHECK_EQ_I64(test, night->below_cents, 99000);
    CHECK_EQ_I64(test, night->income.gross_cents, 131000);
    CHECK_EQ_I64(test, night->income.net_cents, 120000);
    CHECK(test, night->left_known);
    CHECK_EQ_I64(test, night->left_cents, 78400);
    CHECK_EQ_U64(test, night->reasons, 0);
    CHECK(test, night->has_lines);
}

static void t_one_missing_rate_hides_left_and_keeps_the_sum(ctest_t *test) {
    const costs_night *night;
    uint32_t line;
    full_night();
    line = costs_night_kit_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    (void)kit_position(line, KIT_UNNAMED);
    kit_shift(1, KIT_UNNAMED, 7, -1);
    night = kit_reckon(KIT_DAY);
    CHECK(test, !costs_night_kit_row(night, line)->known);
    CHECK_EQ_U64(test, costs_night_kit_row(night, line)->why, COSTS_WHY_NO_RATE);
    CHECK_EQ_U64(test, night->n_unknown, 1);
    CHECK_EQ_I64(test, night->cost_cents, 41600);
    CHECK(test, !night->left_known);
    CHECK_EQ_U64(test, night->reasons, COSTS_NIGHT_LEFT_UNKNOWN_ROW);
}

static void t_no_line_leaves_the_income(ctest_t *test) {
    const costs_night *night;
    costs_night_kit_reset();
    (void)kit_vat(900, 1000, MONEY_COSTS_INCOME_BAR | MONEY_COSTS_INCOME_DOOR);
    kit_sales(KIT_DAY, 109000, 0, 0);
    night = kit_reckon(KIT_DAY);
    CHECK(test, !night->has_lines);
    CHECK_EQ_U64(test, night->n_rows, 0);
    CHECK_EQ_I64(test, night->left_cents, 100000);
}

static void t_vat_and_sales_have_three_states(ctest_t *test) {
    const costs_night *night;
    costs_night_kit_reset();
    night = kit_reckon(KIT_DAY);
    CHECK_EQ_U64(test, night->income.state, COSTS_NIGHT_SALES_ABSENT);
    CHECK_EQ_U64(test, night->reasons, COSTS_NIGHT_LEFT_NO_SALES);
    kit_sales(KIT_DAY, 109000, 22000, 0);
    (void)kit_vat(900, 0, MONEY_COSTS_INCOME_BAR);
    night = kit_reckon(KIT_DAY);
    CHECK_EQ_U64(test, night->income.state, COSTS_NIGHT_SALES_NO_VAT);
    CHECK_EQ_I64(test, night->income.gross_cents, 131000);
    CHECK_EQ_I64(test, night->income.till[COSTS_NIGHT_BAR].net_cents, 100000);
    CHECK(test, !night->income.till[COSTS_NIGHT_DOOR].net_known);
    CHECK(test, night->income.till[COSTS_NIGHT_OTHER].net_known);
    CHECK_EQ_U64(test, night->reasons, COSTS_NIGHT_LEFT_NO_VAT);
    (void)kit_vat(0, 1000, MONEY_COSTS_INCOME_DOOR);
    night = kit_reckon(KIT_DAY);
    CHECK_EQ_U64(test, night->income.state, COSTS_NIGHT_SALES_KNOWN);
    CHECK_EQ_I64(test, night->income.net_cents, 120000);
}

static void t_a_credit_note_and_a_loss_are_negative(ctest_t *test) {
    const costs_night *night;
    uint32_t line;
    costs_night_kit_reset();
    line = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    (void)kit_bill((kit_said){line, KIT_DAY, 0, 0, 0, 5000});
    (void)kit_bill((kit_said){line, KIT_DAY, 0, 1, 0, -800});
    kit_sales(KIT_DAY, 0, 0, 0);
    night = kit_reckon(KIT_DAY);
    CHECK_EQ_I64(test, costs_night_kit_row(night, line)->cents, 4200);
    CHECK_EQ_U64(test, costs_night_kit_row(night, line)->places, 2);
    CHECK(test, night->left_known);
    CHECK_EQ_I64(test, night->left_cents, -4200);
}

static void t_a_loose_shift_hides_left_and_a_monthly_pay_does_not(ctest_t *test) {
    const costs_night *night;
    full_night();
    kit_shift(1, KIT_UNNAMED, 7, 1500);
    kit_shift(2, KIT_UNNAMED, 7, 1500);
    kit_shift(2, KIT_UNNAMED, 8, -1);
    night = kit_reckon(KIT_DAY);
    CHECK_EQ_U64(test, night->n_loose, 1);
    CHECK_EQ_U64(test, night->loose[0].position, KIT_UNNAMED);
    CHECK_EQ_U64(test, night->loose[0].persons, 2);
    CHECK_EQ_I64(test, night->loose[0].pay_cents, 3000);
    CHECK(test, night->loose[0].unpaid);
    CHECK_EQ_I64(test, night->cost_cents, 41600);
    CHECK_EQ_U64(test, night->reasons, COSTS_NIGHT_LEFT_LOOSE_SHIFT);
    kit_salaried(7);
    kit_salaried(8);
    night = kit_reckon(KIT_DAY);
    CHECK_EQ_U64(test, night->n_loose, 0);
    CHECK(test, night->left_known);
}

static void t_one_night_and_the_whole_month_pick_the_same(ctest_t *test) {
    static costs_picked month;
    static costs_night_scratch scratch;
    static costs_night answer;
    costs_night_input input = {.book = &kit_book, .venue = &kit_venue, .sales = &kit_sales_state, .picked = &month, .day = KIT_DAY};
    const costs_night *alone;
    full_night();
    (void)kit_entry((kit_said){8, KIT_DAY + 1, 0, 0, MONEY_COSTS_ENTRY_REAL, 11});
    (void)kit_bill((kit_said){9, KIT_DAY + 2, 0, 0, 0, 12});
    alone = kit_reckon(KIT_DAY);
    costs_pick(&kit_book, KIT_DAY - 20, KIT_DAY + 10, &month);
    costs_night_reckon(&input, &scratch, &answer);
    CHECK_EQ_I64(test, answer.cost_cents, alone->cost_cents);
    CHECK_EQ_I64(test, answer.left_cents, alone->left_cents);
    CHECK_EQ_U64(test, answer.n_rows, alone->n_rows);
}

CTEST_SUITE("costs_night",
            {"twelve_lines_add_up", t_twelve_lines_add_up},
            {"one_missing_rate_hides_left_and_keeps_the_sum", t_one_missing_rate_hides_left_and_keeps_the_sum},
            {"no_line_leaves_the_income", t_no_line_leaves_the_income},
            {"vat_and_sales_have_three_states", t_vat_and_sales_have_three_states},
            {"a_credit_note_and_a_loss_are_negative", t_a_credit_note_and_a_loss_are_negative},
            {"a_loose_shift_hides_left_and_a_monthly_pay_does_not", t_a_loose_shift_hides_left_and_a_monthly_pay_does_not},
            {"one_night_and_the_whole_month_pick_the_same", t_one_night_and_the_whole_month_pick_the_same})
