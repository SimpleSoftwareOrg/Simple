#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_gaps/tests/costs_gaps_kit.h"

static void t_missing_positions_on_one_night_make_one_crew_gap(ctest_t *test) {
    uint32_t bar;
    uint32_t door;
    const costs_gaps *gaps;
    const costs_gap *gap;
    gaps_kit_reset();
    bar = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    door = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_position(bar, 1, GAPS_SINCE);
    (void)gaps_position(door, 2, GAPS_SINCE);
    gaps_event(1, GAPS_JAN + 13, 1);
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 20);
    gap = gaps_get(gaps, "crew-14");
    CHECK_EQ_U64(test, gaps->count, 1);
    CHECK(test, gap != NULL);
    CHECK_EQ_U64(test, gap->kind, COSTS_GAP_CREW);
    CHECK_EQ_U64(test, gap->nights, 1u << 13);
    CHECK_EQ_U64(test, gap->n_lines, 2);
    CHECK_EQ_U64(test, gap->line[0], bar);
    CHECK_EQ_U64(test, gap->line[1], door);
    CHECK(test, !gap->suggested);
}

static void t_same_series_and_lines_merge_different_do_not(ctest_t *test) {
    uint32_t bar;
    uint32_t door;
    const costs_gaps *gaps;
    const costs_gap *merged;
    gaps_kit_reset();
    bar = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    door = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_position(bar, 1, GAPS_SINCE);
    (void)gaps_position(door, 2, GAPS_SINCE);
    gaps_event(1, GAPS_JAN + 1, 1);
    gaps_event(2, GAPS_JAN + 8, 1);
    gaps_event(3, GAPS_JAN + 2, 2);
    gaps_event(4, GAPS_JAN + 9, 1);
    (void)gaps_entry((gaps_said){.line = door, .day = GAPS_JAN + 9, .state = MONEY_COSTS_ENTRY_REAL, .cents = 500});
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 20);
    merged = gaps_get(gaps, "crew-02");
    CHECK_EQ_U64(test, gaps->count, 3);
    CHECK(test, merged != NULL);
    CHECK_EQ_U64(test, merged->nights, (1u << 1) | (1u << 8));
    CHECK(test, gaps_get(gaps, "crew-03") != NULL);
    CHECK_EQ_U64(test, gaps_get(gaps, "crew-10")->n_lines, 1);
    CHECK_EQ_U64(test, gaps_get(gaps, "crew-10")->line[0], bar);
}

static void t_tonight_future_cancelled_and_quiet_nights_skipped(ctest_t *test) {
    uint32_t bar;
    const costs_gaps *gaps;
    gaps_kit_reset();
    bar = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_position(bar, 1, GAPS_SINCE);
    gaps_event(1, GAPS_JAN + 2, 1);
    gaps_cancel(1);
    gaps_sale(GAPS_JAN + 2, 5000);
    gaps_event(2, GAPS_JAN + 5, 1);
    gaps_sale(GAPS_JAN + 5, 5000);
    gaps_event(3, GAPS_JAN + 6, 1);
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 5);
    CHECK_EQ_U64(test, gaps->count, 0);
}

static void t_entered_billed_ended_once_and_investment_skipped(ctest_t *test) {
    uint32_t entered;
    uint32_t billed;
    uint32_t ended;
    uint32_t once;
    uint32_t invest;
    uint32_t end_fact;
    gaps_kit_reset();
    entered = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    billed = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    ended = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    once = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_ONCE, GAPS_SINCE);
    invest = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_INVESTMENT, GAPS_SINCE);
    (void)gaps_position(entered, 1, GAPS_SINCE);
    (void)gaps_position(billed, 2, GAPS_SINCE);
    (void)gaps_position(ended, 3, GAPS_SINCE);
    (void)gaps_position(once, 4, GAPS_SINCE);
    (void)gaps_position(invest, 5, GAPS_SINCE);
    end_fact = gaps_rate_from(ended, GAPS_DEC, 0, 0);
    gaps_rate_state(end_fact, MONEY_COSTS_RATE_IS_ENDED);
    gaps_event(1, GAPS_JAN + 1, 1);
    (void)gaps_entry((gaps_said){.line = entered, .day = GAPS_JAN + 1, .state = MONEY_COSTS_ENTRY_ESTIMATED, .cents = 100});
    (void)gaps_bill((gaps_said){.line = billed, .day = GAPS_JAN + 1, .cents = 200});
    CHECK_EQ_U64(test, gaps_run(GAPS_JAN, GAPS_JAN + 10)->count, 0);
}

static void t_sales_only_night_uses_zero_series_and_caps_eight_lines(ctest_t *test) {
    const costs_gaps *gaps;
    const costs_gap *gap;
    gaps_kit_reset();
    for (uint8_t pos = 1; pos <= 9; pos++) {
        uint32_t line = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
        (void)gaps_position(line, pos, GAPS_SINCE);
    }
    gaps_sale(GAPS_JAN, 1000);
    gaps_sale(GAPS_JAN + 3, 2000);
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 10);
    gap = gaps_get(gaps, "crew-01");
    CHECK_EQ_U64(test, gaps->count, 1);
    CHECK(test, gap != NULL);
    CHECK_EQ_U64(test, gap->nights, 1u | (1u << 3));
    CHECK_EQ_U64(test, gap->n_lines, COSTS_GAP_LINES_MAX);
    CHECK_EQ_U64(test, gap->line[7], 8);
}

CTEST_SUITE("costs_gaps_crew",
            {"missing_positions_on_one_night_make_one_crew_gap", t_missing_positions_on_one_night_make_one_crew_gap},
            {"same_series_and_lines_merge_different_do_not", t_same_series_and_lines_merge_different_do_not},
            {"tonight_future_cancelled_and_quiet_nights_skipped", t_tonight_future_cancelled_and_quiet_nights_skipped},
            {"entered_billed_ended_once_and_investment_skipped", t_entered_billed_ended_once_and_investment_skipped},
            {"sales_only_night_uses_zero_series_and_caps_eight_lines",
             t_sales_only_night_uses_zero_series_and_caps_eight_lines})
