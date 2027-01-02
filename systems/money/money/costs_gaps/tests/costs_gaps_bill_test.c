#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_gaps/tests/costs_gaps_kit.h"

static void t_unknown_monthly_line_is_a_bill_gap(ctest_t *test) {
    uint32_t rent;
    const costs_gaps *gaps;
    const costs_gap *gap;
    gaps_kit_reset();
    rent = gaps_line(MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST, GAPS_JAN);
    gaps = gaps_run(GAPS_JAN, GAPS_JAN);
    gap = gaps_get(gaps, "bill-1");
    CHECK_EQ_U64(test, gaps->count, 1);
    CHECK(test, gap != NULL);
    CHECK_EQ_U64(test, gap->kind, COSTS_GAP_BILL);
    CHECK_EQ_U64(test, gap->nights, 0);
    CHECK_EQ_U64(test, gap->entries, 1);
    CHECK_EQ_U64(test, gap->line[0], rent);
    CHECK(test, !gap->suggested);
}

static void t_estimated_monthly_rate_asks_only_after_month_ends(ctest_t *test) {
    uint32_t power;
    uint32_t fact;
    const costs_gap *gap;
    gaps_kit_reset();
    power = gaps_line(MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST, GAPS_SINCE);
    fact = gaps_rate_from(power, GAPS_SINCE, 62000, 1);
    gaps_rate_est(fact, 2000);
    CHECK_EQ_U64(test, gaps_run(GAPS_JAN, GAPS_LAST_JAN)->count, 0);
    gap = gaps_get(gaps_run(GAPS_JAN, GAPS_LAST_JAN + 1), "bill-1");
    CHECK(test, gap != NULL);
    CHECK_EQ_U64(test, gap->kind, COSTS_GAP_BILL);
    CHECK(test, gap->suggested);
    CHECK_EQ_I64(test, gap->each_cents, 62000);
    CHECK_EQ_I64(test, gap->since_day, GAPS_SINCE);
    (void)gaps_entry((gaps_said){.line = power, .day = GAPS_JAN, .state = MONEY_COSTS_ENTRY_ESTIMATED, .cents = 60000});
    CHECK_EQ_U64(test, gaps_run(GAPS_JAN, GAPS_LAST_JAN + 1)->count, 0);
}

static void t_bill_entry_fixed_once_investment_and_ended_not_gaps(ctest_t *test) {
    uint32_t fixed;
    uint32_t billed;
    uint32_t once;
    uint32_t invest;
    uint32_t ended;
    uint32_t later;
    uint32_t end_fact;
    gaps_kit_reset();
    fixed = gaps_line(MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(fixed, GAPS_SINCE, 50000, 1);
    billed = gaps_line(MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST, GAPS_SINCE);
    gaps_rate_est(gaps_rate_from(billed, GAPS_SINCE, 20000, 1), 0);
    (void)gaps_bill((gaps_said){.line = billed, .day = GAPS_JAN, .cents = 19500});
    once = gaps_line(MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_ONCE, GAPS_SINCE);
    invest = gaps_line(MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_INVESTMENT, GAPS_SINCE);
    ended = gaps_line(MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST, GAPS_SINCE);
    end_fact = gaps_rate_from(ended, GAPS_DEC, 0, 0);
    gaps_rate_state(end_fact, MONEY_COSTS_RATE_IS_ENDED);
    later = gaps_line(MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST, GAPS_FEB);
    (void)once;
    (void)invest;
    (void)later;
    CHECK_EQ_U64(test, gaps_run(GAPS_JAN, GAPS_LAST_JAN + 10)->count, 0);
}

static void t_partial_entry_leaves_monthly_bill_gap(ctest_t *test) {
    uint32_t power;
    const costs_gap *gap;
    gaps_kit_reset();
    power = gaps_line(MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(power, GAPS_SINCE, 62000, 1);
    (void)gaps_entry((gaps_said){.line = power, .day = GAPS_JAN, .part = 1, .state = MONEY_COSTS_ENTRY_REAL, .cents = 500});
    gap = gaps_get(gaps_run(GAPS_JAN, GAPS_JAN + 10), "bill-1");
    CHECK(test, gap != NULL);
    CHECK(test, !gap->suggested);
    CHECK_EQ_I64(test, gap->each_cents, 0);
}

static void t_february_entry_does_not_hide_january_bill_gap(ctest_t *test) {
    uint32_t rent;
    const costs_gaps *gaps;
    const costs_gap *gap;
    gaps_kit_reset();
    rent = gaps_line(MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST, GAPS_JAN);
    (void)gaps_entry((gaps_said){.line = rent, .day = GAPS_FEB, .state = MONEY_COSTS_ENTRY_REAL, .cents = 50000});
    gaps = gaps_run(GAPS_JAN, GAPS_FEB);
    gap = gaps_get(gaps, "bill-1");
    CHECK_EQ_U64(test, gaps->count, 1u);
    CHECK(test, gap != NULL && gap->kind == COSTS_GAP_BILL);
}

CTEST_SUITE("costs_gaps_bill",
            {"unknown_monthly_line_is_a_bill_gap", t_unknown_monthly_line_is_a_bill_gap},
            {"estimated_monthly_rate_asks_only_after_month_ends", t_estimated_monthly_rate_asks_only_after_month_ends},
            {"bill_entry_fixed_once_investment_and_ended_not_gaps",
             t_bill_entry_fixed_once_investment_and_ended_not_gaps},
            {"partial_entry_leaves_monthly_bill_gap", t_partial_entry_leaves_monthly_bill_gap},
            {"february_entry_does_not_hide_january_bill_gap", t_february_entry_does_not_hide_january_bill_gap})
