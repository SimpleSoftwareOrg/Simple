#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/costs_month/tests/costs_month_kit.h"

enum { NIGHTS = 7, THURSDAY_14 = KIT_JANUARY + 13, LATER = KIT_JANUARY + 22 };

static void picture_nights(uint32_t night_line) {
    static const int32_t day[NIGHTS] = {0, 1, 6, 7, 8, 13, 14};
    static const int64_t income[NIGHTS] = {241000, 418000, 174500, 396000, 463000, 216667, 560833};
    static const int64_t cost[NIGHTS] = {132000, 161000, 87000, 148000, 165500, 61000, 171100};
    for (uint8_t index = 0; index < NIGHTS; index++) {
        uint8_t event = (index + 1) & UINT8_MAX;
        kit_night_income(KIT_JANUARY + day[index], event, income[index]);
        (void)kit_entry((kit_said){night_line, KIT_JANUARY + day[index], 0, 0, MONEY_COSTS_ENTRY_REAL, cost[index]});
    }
    kit_sales_state.nights[0].tip_cents = 121240;
}

static void two_missing_on_thursday(void) {
    for (uint8_t position = KIT_BAR; position <= KIT_DOORMAN; position++) {
        uint32_t line = costs_night_kit_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
        (void)kit_position(line, position);
        for (uint8_t event = 1; event <= NIGHTS; event++) kit_shift(event, position, position, event == 6 ? -1 : 0);
    }
}

static void picture_month(void) {
    uint32_t night_line;
    uint32_t once;
    uint32_t desk;
    kit_month_reset();
    night_line = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    picture_nights(night_line);
    two_missing_on_thursday();
    (void)kit_vat(0, 0, MONEY_COSTS_INCOME_ALL);
    (void)kit_month_line(MONEY_COSTS_IS_COST, 500000);
    (void)kit_month_line(MONEY_COSTS_IS_COST, 62000);
    kit_book.rate[kit_book.n_rates - 1].said.estimated = 1;
    (void)kit_month_line(MONEY_COSTS_IS_SET_ASIDE, 50000);
    once = kit_month_line(MONEY_COSTS_IS_ONCE, 0);
    (void)kit_entry((kit_said){once, KIT_JANUARY, 0, 0, MONEY_COSTS_ENTRY_REAL, 24000});
    (void)kit_month_line(MONEY_COSTS_IS_COST, 18000);
    desk = kit_month_line(MONEY_COSTS_IS_INVESTMENT, 0);
    (void)kit_entry((kit_said){desk, KIT_JANUARY, 0, 0, MONEY_COSTS_ENTRY_REAL, 190000});
    kit_goods.net_cents = 431000;
    kit_goods.items_without_price = 3;
}

static void t_the_month_of_the_picture(ctest_t *test) {
    const costs_month *month;
    picture_month();
    month = kit_month(KIT_JANUARY, KIT_JANUARY + 20);
    CHECK_EQ_U64(test, month->n_nights, NIGHTS);
    CHECK_EQ_I64(test, month->night[0].day, KIT_JANUARY + 14);
    CHECK_EQ_I64(test, month->night[0].left_cents, 389733);
    CHECK_EQ_I64(test, month->net_cents, 2470000);
    CHECK_EQ_I64(test, month->gross_cents, 2470000);
    CHECK_EQ_I64(test, month->night_cents, 925600);
    CHECK_EQ_I64(test, month->month_cents, 654000);
    CHECK(test, month->left_known);
    CHECK_EQ_I64(test, month->left_cents, 459400);
    CHECK_EQ_I64(test, month->tip_cents, 121240);
    CHECK_EQ_U64(test, month->n_with_income, NIGHTS);
    CHECK_EQ_U64(test, month->n_incomplete, 1);
    CHECK_EQ_U64(test, kit_night_row(month, THURSDAY_14)->missing, 2);
    CHECK(test, !kit_night_row(month, THURSDAY_14)->left_known);
    CHECK_EQ_U64(test, month->n_unknown_rows, 2);
    CHECK_EQ_U64(test, month->n_rows, 5);
    CHECK_EQ_U64(test, month->n_below, 1);
    CHECK_EQ_I64(test, month->below[0].cents, 190000);
    CHECK_EQ_U64(test, month->gaps, COSTS_MONTH_GAP_NIGHT_COST | COSTS_MONTH_GAP_GOODS);
    CHECK(test, month->estimated);
    CHECK(test, month->open);
    CHECK(test, month->begun);
    CHECK(test, !kit_month(KIT_JANUARY, KIT_LAST_OF_JANUARY + 1)->open);
}

static void t_a_night_to_come_waits_with_its_deposit(ctest_t *test) {
    const costs_month *month;
    uint32_t line;
    kit_month_reset();
    line = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    kit_event(1, LATER, 1);
    (void)kit_entry((kit_said){line, LATER, 0, 0, MONEY_COSTS_ENTRY_REAL, 900});
    month = kit_month(KIT_JANUARY, KIT_JANUARY + 3);
    CHECK_EQ_U64(test, month->n_to_come, 1);
    CHECK_EQ_U64(test, month->n_nights, 0);
    CHECK_EQ_I64(test, month->night_cents, 0);
    month = kit_month(KIT_JANUARY, LATER);
    CHECK_EQ_U64(test, month->n_to_come, 1);
    CHECK_EQ_U64(test, month->n_nights, 0);
    kit_sales(LATER, 5000, 0, 0);
    month = kit_month(KIT_JANUARY, LATER);
    CHECK_EQ_U64(test, month->n_to_come, 0);
    CHECK_EQ_I64(test, month->night_cents, 900);
}

static void t_a_cost_of_a_later_day_is_said_apart(ctest_t *test) {
    const costs_month *month;
    uint32_t line;
    uint32_t desk;
    kit_month_reset();
    (void)kit_vat(0, 0, MONEY_COSTS_INCOME_ALL);
    line = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    desk = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_INVESTMENT);
    kit_night_income(KIT_JANUARY + 2, 1, 5000);
    (void)kit_entry((kit_said){line, KIT_JANUARY + 2, 0, 0, MONEY_COSTS_ENTRY_REAL, 1000});
    (void)kit_entry((kit_said){line, KIT_JANUARY + 27, 0, 0, MONEY_COSTS_ENTRY_REAL, 30000});
    (void)kit_bill((kit_said){line, KIT_JANUARY + 28, 0, 0, 0, 700});
    (void)kit_entry((kit_said){desk, KIT_JANUARY + 27, 0, 0, MONEY_COSTS_ENTRY_REAL, 90000});
    (void)kit_entry((kit_said){line, KIT_FEBRUARY, 0, 0, MONEY_COSTS_ENTRY_REAL, 11});
    month = kit_month(KIT_JANUARY, KIT_JANUARY + 9);
    CHECK_EQ_I64(test, month->left_cents, 4000);
    CHECK_EQ_I64(test, month->night_cents, 1000);
    CHECK_EQ_I64(test, month->ahead_cents, 30700);
    CHECK_EQ_I64(test, month->ahead_below_cents, 90000);
    CHECK_EQ_U64(test, month->n_below, 0);
    month = kit_month(KIT_JANUARY, KIT_JANUARY + 27);
    CHECK_EQ_I64(test, month->night_cents, 31000);
    CHECK_EQ_I64(test, month->ahead_cents, 700);
    CHECK_EQ_I64(test, month->ahead_below_cents, 0);
    CHECK_EQ_I64(test, kit_month(KIT_JANUARY, KIT_FEBRUARY)->ahead_cents, 0);
}

static void t_only_what_was_entered_for_a_night_to_come_is_said(ctest_t *test) {
    const costs_month *month;
    uint32_t crew;
    kit_month_reset();
    crew = costs_night_kit_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    (void)kit_rate(crew, 400, 0);
    (void)kit_position(crew, KIT_BAR);
    (void)kit_rate(costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST), 5000, 0);
    kit_event(1, LATER, 1);
    kit_shift(1, KIT_BAR, 1, 0);
    kit_shift(1, KIT_BAR, 2, 0);
    CHECK_EQ_I64(test, kit_month(KIT_JANUARY, LATER)->ahead_cents, 0);
    (void)kit_entry((kit_said){crew, LATER, 0, 0, MONEY_COSTS_ENTRY_REAL, 650});
    month = kit_month(KIT_JANUARY, LATER);
    CHECK_EQ_U64(test, month->n_to_come, 1);
    CHECK_EQ_I64(test, month->ahead_cents, 650);
    CHECK_EQ_I64(test, month->night_cents, 0);
}

static void t_a_month_not_begun_has_no_result(ctest_t *test) {
    const costs_month *month;
    picture_month();
    month = kit_month(KIT_JANUARY, KIT_JANUARY - 1);
    CHECK(test, !month->begun);
    CHECK(test, month->open);
    CHECK(test, month->has_lines);
    CHECK(test, !month->left_known);
    CHECK_EQ_U64(test, month->n_to_come, NIGHTS);
    CHECK_EQ_U64(test, month->n_rows, 0);
    CHECK_EQ_I64(test, month->month_cents, 0);
}

static void t_a_deposit_follows_its_moved_event_to_the_next_month(ctest_t *test) {
    uint32_t line;
    kit_month_reset();
    line = costs_night_kit_line(MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_IS_COST);
    kit_event(1, KIT_JANUARY + 5, 1);
    (void)kit_entry((kit_said){line, KIT_JANUARY + 5, 1, 0, MONEY_COSTS_ENTRY_REAL, 700});
    kit_move(1, KIT_FEBRUARY + 2);
    CHECK_EQ_I64(test, kit_month(KIT_JANUARY, KIT_MARCH)->night_cents, 0);
    CHECK_EQ_I64(test, kit_month(KIT_FEBRUARY, KIT_MARCH)->night_cents, 700);
}

static void t_a_cancelled_night_with_a_real_cost_is_a_row(ctest_t *test) {
    const costs_month *month;
    uint32_t line;
    kit_month_reset();
    line = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    kit_event(1, KIT_JANUARY + 2, 1);
    kit_cancel(1);
    CHECK_EQ_U64(test, kit_month(KIT_JANUARY, KIT_MARCH)->n_nights, 0);
    (void)kit_entry((kit_said){line, KIT_JANUARY + 2, 0, 0, MONEY_COSTS_ENTRY_ESTIMATED, 100});
    CHECK_EQ_U64(test, kit_month(KIT_JANUARY, KIT_MARCH)->n_nights, 0);
    (void)kit_entry((kit_said){line, KIT_JANUARY + 2, 0, 1, MONEY_COSTS_ENTRY_REAL, 250});
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK_EQ_U64(test, month->n_nights, 1);
    CHECK(test, !month->night[0].took_place);
    CHECK_EQ_I64(test, month->night_cents, 250);
    CHECK_EQ_U64(test, month->gaps & COSTS_MONTH_GAP_NO_SALES, 0);
}

static void t_sales_of_a_cancelled_night_are_not_lost(ctest_t *test) {
    const costs_month *month;
    kit_month_reset();
    (void)kit_vat(0, 0, MONEY_COSTS_INCOME_ALL);
    kit_night_income(KIT_JANUARY + 2, 1, 3000);
    kit_cancel(1);
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK_EQ_U64(test, month->n_nights, 1);
    CHECK(test, !month->night[0].took_place);
    CHECK_EQ_I64(test, month->net_cents, 3000);
}

static void read_by_receipts(int32_t read_to) {
    kit_sales_state.nights[kit_sales_state.n_nights - 1].source = MONEY_SOURCE_RECEIPTS;
    kit_sales_state.taken_up_to_utc = eutime_night_start_utc(read_to, MONEY_SALES_SHARED_UTC_OFFSET_S);
}

static void require_final(ctest_t *test, const costs_month *month, int32_t day, bool final) {
    CHECK(test, money_sales_shared_night_final(&kit_sales_state, day) == final);
    CHECK(test, kit_night_row(month, day)->final == final);
    CHECK_EQ_U64(test, month->n_not_final, final ? 0 : 1);
    CHECK_EQ_U64(test, month->gaps & COSTS_MONTH_GAP_NOT_FINAL, final ? 0 : COSTS_MONTH_GAP_NOT_FINAL);
    CHECK_EQ_I64(test, month->net_cents, 3000);
}

static void t_a_till_not_read_to_the_end_says_more_can_come(ctest_t *test) {
    const costs_month *month;
    kit_month_reset();
    (void)kit_vat(0, 0, MONEY_COSTS_INCOME_ALL);
    kit_night_income(KIT_LAST_OF_JANUARY, 1, 3000);
    read_by_receipts(KIT_LAST_OF_JANUARY);
    month = kit_month(KIT_JANUARY, KIT_FEBRUARY);
    CHECK(test, !month->open);
    require_final(test, month, KIT_LAST_OF_JANUARY, false);
    read_by_receipts(KIT_FEBRUARY);
    require_final(test, kit_month(KIT_JANUARY, KIT_FEBRUARY), KIT_LAST_OF_JANUARY, true);
}

static void t_a_night_entered_by_hand_is_as_the_card_says(ctest_t *test) {
    kit_month_reset();
    (void)kit_vat(0, 0, MONEY_COSTS_INCOME_ALL);
    kit_night_income(KIT_JANUARY, 1, 3000);
    require_final(test, kit_month(KIT_JANUARY, KIT_FEBRUARY), KIT_JANUARY, true);
}

static void t_only_nights_that_add_a_gap_are_incomplete(ctest_t *test) {
    const costs_month *month;
    uint32_t line;
    uint32_t desk;
    kit_month_reset();
    line = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    desk = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_INVESTMENT);
    kit_event(1, KIT_JANUARY + 2, 1);
    kit_cancel(1);
    (void)kit_entry((kit_said){line, KIT_JANUARY + 2, 0, 0, MONEY_COSTS_ENTRY_REAL, 250});
    (void)kit_entry((kit_said){desk, KIT_JANUARY + 9, 0, 0, MONEY_COSTS_ENTRY_REAL, 900});
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK_EQ_U64(test, month->n_nights, 1);
    CHECK_EQ_U64(test, month->n_incomplete, 0);
    CHECK_EQ_U64(test, month->gaps, 0);
    CHECK_EQ_U64(test, month->n_below, 1);
    CHECK_EQ_I64(test, month->below[0].cents, 900);
}

static void t_a_past_night_without_sales_counts_its_costs(ctest_t *test) {
    const costs_month *month;
    uint32_t line;
    kit_month_reset();
    line = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    (void)kit_rate(line, 400, 0);
    kit_event(1, KIT_JANUARY, 1);
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK_EQ_I64(test, month->night_cents, 400);
    CHECK_EQ_U64(test, month->n_with_income, 0);
    CHECK_EQ_U64(test, month->n_incomplete, 1);
    CHECK_EQ_U64(test, month->gaps, COSTS_MONTH_GAP_NO_SALES);
    CHECK(test, month->left_known);
    CHECK_EQ_I64(test, month->left_cents, -400);
}

static void t_a_night_without_vat_leaves_the_gross_only(ctest_t *test) {
    const costs_month *month;
    picture_month();
    kit_book.n_income = 0;
    (void)kit_vat(0, 0, MONEY_COSTS_INCOME_DOOR);
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK(test, !month->net_known);
    CHECK(test, !month->left_known);
    CHECK_EQ_I64(test, month->net_cents, 0);
    CHECK_EQ_I64(test, month->gross_cents, 2470000);
    CHECK((test), (month->gaps & COSTS_MONTH_GAP_NO_VAT) != 0);
}

static void t_goods_not_known_leave_the_figure_without_them(ctest_t *test) {
    const costs_month *month;
    picture_month();
    kit_goods.known = false;
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK_EQ_I64(test, month->left_cents, 890400);
    CHECK((test), (month->gaps & COSTS_MONTH_GAP_GOODS) != 0);
    kit_goods = (costs_month_goods){.net_cents = 431000, .known = true};
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK_EQ_U64(test, month->gaps & COSTS_MONTH_GAP_GOODS, 0);
    CHECK_EQ_I64(test, month->left_cents, 459400);
}

static void t_no_line_leaves_income_and_nights(ctest_t *test) {
    const costs_month *month;
    kit_month_reset();
    (void)kit_vat(0, 0, MONEY_COSTS_INCOME_ALL);
    kit_night_income(KIT_JANUARY + 1, 1, 8000);
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK(test, !month->has_lines);
    CHECK_EQ_U64(test, month->n_nights, 1);
    CHECK(test, !month->left_known);
    CHECK_EQ_I64(test, month->left_cents, 0);
    CHECK_EQ_I64(test, month->net_cents, 8000);
    CHECK(test, !month->estimated == !month->goods.known);
}

static void t_nights_known_by_totals_have_no_tips(ctest_t *test) {
    kit_month_reset();
    (void)kit_vat(0, 0, MONEY_COSTS_INCOME_ALL);
    kit_night_income(KIT_JANUARY + 1, 1, 8000);
    kit_night_income(KIT_JANUARY + 2, 2, 9000);
    for (uint32_t index = 0; index < 2; index++) kit_sales_state.nights[index].source = MONEY_SOURCE_RECEIPTS;
    kit_sales_state.nights[0].tip_cents = 700;
    CHECK_EQ_U64(test, kit_month(KIT_JANUARY, KIT_MARCH)->n_tips_unknown, 0);
    kit_sales_state.nights[1].source = MONEY_SOURCE_TOTALS;
    const costs_month *month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK_EQ_U64(test, month->n_tips_unknown, 1);
    CHECK_EQ_U64(test, month->n_with_income, 2);
    CHECK_EQ_I64(test, month->tip_cents, 700);
}

static void t_a_past_night_without_income_has_no_tips(ctest_t *test) {
    kit_month_reset();
    (void)kit_vat(0, 0, MONEY_COSTS_INCOME_ALL);
    kit_night_income(KIT_JANUARY + 1, 1, 8000);
    kit_sales_state.nights[0].source = MONEY_SOURCE_RECEIPTS;
    kit_sales_state.nights[0].tip_cents = 200;
    kit_event(2, KIT_JANUARY + 2, 1);
    const costs_month *month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK_EQ_U64(test, month->n_with_income, 1);
    CHECK_EQ_U64(test, month->n_tips_unknown, 1);
    CHECK_EQ_I64(test, month->tip_cents, 200);
    CHECK_EQ_U64(test, kit_month(KIT_JANUARY, KIT_JANUARY + 2)->n_tips_unknown, 0);
    kit_month_reset();
    kit_event(2, KIT_JANUARY + 2, 1);
    CHECK_EQ_U64(test, kit_month(KIT_JANUARY, KIT_MARCH)->n_tips_unknown, 1);
}

CTEST_SUITE("costs_month",
            {"the_month_of_the_picture", t_the_month_of_the_picture},
            {"a_night_to_come_waits_with_its_deposit", t_a_night_to_come_waits_with_its_deposit},
            {"a_cost_of_a_later_day_is_said_apart", t_a_cost_of_a_later_day_is_said_apart},
            {"only_what_was_entered_for_a_night_to_come_is_said", t_only_what_was_entered_for_a_night_to_come_is_said},
            {"a_month_not_begun_has_no_result", t_a_month_not_begun_has_no_result},
            {"a_deposit_follows_its_moved_event_to_the_next_month",
             t_a_deposit_follows_its_moved_event_to_the_next_month},
            {"a_cancelled_night_with_a_real_cost_is_a_row", t_a_cancelled_night_with_a_real_cost_is_a_row},
            {"sales_of_a_cancelled_night_are_not_lost", t_sales_of_a_cancelled_night_are_not_lost},
            {"a_till_not_read_to_the_end_says_more_can_come", t_a_till_not_read_to_the_end_says_more_can_come},
            {"a_night_entered_by_hand_is_as_the_card_says", t_a_night_entered_by_hand_is_as_the_card_says},
            {"only_nights_that_add_a_gap_are_incomplete", t_only_nights_that_add_a_gap_are_incomplete},
            {"a_past_night_without_sales_counts_its_costs", t_a_past_night_without_sales_counts_its_costs},
            {"a_night_without_vat_leaves_the_gross_only", t_a_night_without_vat_leaves_the_gross_only},
            {"goods_not_known_leave_the_figure_without_them", t_goods_not_known_leave_the_figure_without_them},
            {"no_line_leaves_income_and_nights", t_no_line_leaves_income_and_nights},
            {"nights_known_by_totals_have_no_tips", t_nights_known_by_totals_have_no_tips},
            {"a_past_night_without_income_has_no_tips", t_a_past_night_without_income_has_no_tips})
