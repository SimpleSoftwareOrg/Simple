#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_gaps/tests/costs_gaps_kit.h"

static void t_silent_early_nights_before_first_rate_and_usual_are_a_gap(ctest_t *test) {
    uint32_t clean;
    const costs_month *month;
    const costs_gaps *gaps;
    const costs_gap *gap;
    gaps_kit_reset();
    clean = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(clean, GAPS_JAN + 14, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_usual_from(clean, GAPS_JAN + 14, 24, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN + 1, 1);
    gaps_event(2, GAPS_JAN + 8, 1);
    gaps_event(3, GAPS_JAN + 15, 1);
    month = gaps_month_run(GAPS_JAN, GAPS_JAN + 20);
    CHECK_EQ_U64(test, month->n_unknown_rows, 0);
    CHECK_EQ_U64(test, month->gaps & COSTS_MONTH_GAP_NIGHT_COST, 0);
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 20);
    gap = gaps_get(gaps, "line-1");
    CHECK_EQ_U64(test, gaps->count, 1);
    CHECK(test, gap != NULL);
    CHECK_EQ_U64(test, gap->kind, COSTS_GAP_LINE);
    CHECK_EQ_U64(test, gap->nights, (1u << 1) | (1u << 8));
    CHECK(test, gap->suggested);
    CHECK_EQ_U64(test, gap->each_number, 24);
    CHECK_EQ_I64(test, gap->each_cents, 6000);
    CHECK_EQ_I64(test, gap->since_day, GAPS_JAN + 14);
}

static void t_rate_before_month_and_usual_later_combines_suggestion(ctest_t *test) {
    uint32_t clean;
    const costs_gap *gap;
    gaps_kit_reset();
    clean = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(clean, GAPS_DEC, 1200, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_usual_from(clean, GAPS_JAN + 10, 20, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN + 2, 1);
    gap = gaps_get(gaps_run(GAPS_JAN, GAPS_JAN + 5), "line-1");
    CHECK(test, gap != NULL);
    CHECK(test, gap->suggested);
    CHECK_EQ_U64(test, gap->each_number, 20);
    CHECK_EQ_I64(test, gap->each_cents, 6000);
    CHECK_EQ_I64(test, gap->since_day, GAPS_JAN + 10);
}

static void t_suggestion_uses_prior_rate_when_none_blocks_month(ctest_t *test) {
    uint32_t dj;
    uint32_t block;
    const costs_gap *gap;
    gaps_kit_reset();
    dj = gaps_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(dj, GAPS_DEC, 15000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_usual_from(dj, GAPS_DEC, 4, MONEY_COSTS_WEEKDAYS_ALL);
    block = gaps_rate_from(dj, GAPS_JAN, 0, 0);
    gaps_book.rate[gaps_book.n_rates - 1].said.none_days = MONEY_COSTS_WEEKDAYS_ALL;
    (void)block;
    gaps_event(1, GAPS_JAN + 2, 1);
    gap = gaps_get(gaps_run(GAPS_JAN, GAPS_JAN + 10), "line-1");
    CHECK(test, gap != NULL);
    CHECK(test, gap->suggested);
    CHECK_EQ_U64(test, gap->each_number, 4);
    CHECK_EQ_I64(test, gap->each_cents, 15000);
    CHECK_EQ_I64(test, gap->since_day, GAPS_DEC);
}

static void t_no_suggestion_without_usual_or_for_share_of_door(ctest_t *test) {
    uint32_t hourly;
    uint32_t door_share;
    const costs_gaps *gaps;
    gaps_kit_reset();
    hourly = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    door_share = gaps_line(MONEY_COSTS_SHARE_OF_DOOR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(hourly, GAPS_JAN + 10, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_rate_from(door_share, GAPS_JAN + 10, 2000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN + 2, 1);
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 20);
    CHECK_EQ_U64(test, gaps->count, 2);
    CHECK(test, gaps_get(gaps, "line-1") != NULL && !gaps_get(gaps, "line-1")->suggested);
    CHECK(test, gaps_get(gaps, "line-2") != NULL && !gaps_get(gaps, "line-2")->suggested);
}

static void t_weekday_and_series_filter_silent_rate_and_once_skipped(ctest_t *test) {
    uint32_t fri_line;
    uint32_t ser_line;
    uint32_t once_line;
    uint32_t fact;
    const costs_gaps *gaps;
    gaps_kit_reset();
    fri_line = gaps_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    ser_line = gaps_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    once_line = gaps_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_ONCE, GAPS_SINCE);
    (void)gaps_rate_from(fri_line, GAPS_JAN + 14, 5000, 1u << 4);
    fact = gaps_rate_from(ser_line, GAPS_JAN + 14, 5000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_rate_series(fact, 9);
    (void)gaps_rate_from(once_line, GAPS_JAN + 14, 5000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN + 2, 1);
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 20);
    CHECK_EQ_U64(test, gaps->count, 0);
    gaps_event(2, GAPS_JAN + 7, 9);
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 20);
    CHECK_EQ_U64(test, gaps->count, 2);
    CHECK_EQ_U64(test, gaps_get(gaps, "line-1")->nights, 1u << 7);
    CHECK_EQ_U64(test, gaps_get(gaps, "line-2")->nights, 1u << 7);
}

static void t_same_day_end_and_none_suppress_silent_gap(ctest_t *test) {
    uint32_t sound;
    uint32_t lights;
    uint32_t end_fact;
    gaps_kit_reset();
    sound = gaps_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    lights = gaps_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(sound, GAPS_JAN + 14, 10000, MONEY_COSTS_WEEKDAYS_ALL);
    end_fact = gaps_rate_from(sound, GAPS_JAN + 14, 0, 0);
    gaps_rate_state(end_fact, MONEY_COSTS_RATE_IS_ENDED);
    (void)gaps_rate_from(lights, GAPS_JAN + 14, 10000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_rate_from(lights, GAPS_JAN + 14, 0, 0);
    gaps_book.rate[gaps_book.n_rates - 1].said.none_days = MONEY_COSTS_WEEKDAYS_ALL;
    gaps_event(1, GAPS_JAN + 1, 1);
    CHECK_EQ_U64(test, gaps_month_run(GAPS_JAN, GAPS_JAN + 20)->n_unknown_rows, 0);
    CHECK_EQ_U64(test, gaps_run(GAPS_JAN, GAPS_JAN + 20)->count, 0);
}

static void t_usual_zero_clears_earlier_usual(ctest_t *test) {
    uint32_t clean;
    const costs_gap *gap;
    gaps_kit_reset();
    clean = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(clean, GAPS_JAN + 14, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_usual_from(clean, GAPS_JAN + 14, 24, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_usual_from(clean, GAPS_JAN + 14, 0, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN + 8, 1);
    gap = gaps_get(gaps_run(GAPS_JAN, GAPS_JAN + 20), "line-1");
    CHECK(test, gap != NULL);
    if (gap != NULL) CHECK(test, !gap->suggested);
}

static void t_suggestion_checks_weekday_and_all_events(ctest_t *test) {
    uint32_t clean;
    uint32_t fact;
    const costs_gap *gap;
    gaps_kit_reset();
    clean = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(clean, GAPS_JAN + 14, 1000, 1u << 4);
    (void)gaps_rate_from(clean, GAPS_JAN + 14, 3000, 1u << 5);
    (void)gaps_usual_from(clean, GAPS_JAN + 14, 4, 1u << 5);
    gaps_event(1, GAPS_JAN, 1);
    gap = gaps_get(gaps_run(GAPS_JAN, GAPS_JAN + 20), "line-1");
    CHECK(test, gap != NULL && !gap->suggested);
    gaps_kit_reset();
    clean = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    fact = gaps_rate_from(clean, GAPS_JAN + 8, 2000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_rate_series(fact, 2);
    (void)gaps_rate_from(clean, GAPS_JAN + 27, 9000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_usual_series(gaps_usual_from(clean, GAPS_JAN + 8, 4, MONEY_COSTS_WEEKDAYS_ALL), 2);
    gaps_event(1, GAPS_JAN + 7, 1);
    gaps_event(2, GAPS_JAN + 7, 2);
    gap = gaps_get(gaps_run(GAPS_JAN, GAPS_JAN + 20), "line-1");
    CHECK(test, gap != NULL && gap->suggested);
    CHECK_EQ_I64(test, gap->each_cents, 2000);
}

static void t_conflicting_vat_or_paid_gives_no_suggestion(ctest_t *test) {
    uint32_t clean;
    uint32_t first_rate;
    uint32_t second_rate;
    const costs_gap *gap;
    gaps_kit_reset();
    clean = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    first_rate = gaps_rate_from(clean, GAPS_JAN + 10, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_rate_series(first_rate, 1);
    gaps_book.rate[0].said.vat = 2000;
    gaps_book.rate[0].said.paid = MONEY_COSTS_PAID_CASH;
    second_rate = gaps_rate_from(clean, GAPS_JAN + 10, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_rate_series(second_rate, 2);
    gaps_book.rate[1].said.vat = 2000;
    gaps_book.rate[1].said.paid = MONEY_COSTS_PAID_BANK;
    (void)gaps_usual_from(clean, GAPS_JAN + 10, 4, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_event(1, GAPS_JAN + 7, 1);
    gaps_event(2, GAPS_JAN + 7, 2);
    gap = gaps_get(gaps_run(GAPS_JAN, GAPS_JAN + 20), "line-1");
    CHECK(test, gap != NULL && !gap->suggested);
    gaps_book.rate[1].said.paid = MONEY_COSTS_PAID_CASH;
    gaps_book.rate[1].said.vat = 0;
    gap = gaps_get(gaps_run(GAPS_JAN, GAPS_JAN + 20), "line-1");
    CHECK(test, gap != NULL && !gap->suggested);
}

CTEST_SUITE("costs_gaps_line",
            {"silent_early_nights_before_first_rate_and_usual_are_a_gap",
             t_silent_early_nights_before_first_rate_and_usual_are_a_gap},
            {"rate_before_month_and_usual_later_combines_suggestion",
             t_rate_before_month_and_usual_later_combines_suggestion},
            {"suggestion_uses_prior_rate_when_none_blocks_month", t_suggestion_uses_prior_rate_when_none_blocks_month},
            {"no_suggestion_without_usual_or_for_share_of_door", t_no_suggestion_without_usual_or_for_share_of_door},
            {"weekday_and_series_filter_silent_rate_and_once_skipped",
             t_weekday_and_series_filter_silent_rate_and_once_skipped},
            {"same_day_end_and_none_suppress_silent_gap", t_same_day_end_and_none_suppress_silent_gap},
            {"usual_zero_clears_earlier_usual", t_usual_zero_clears_earlier_usual},
            {"suggestion_checks_weekday_and_all_events", t_suggestion_checks_weekday_and_all_events},
            {"conflicting_vat_or_paid_gives_no_suggestion", t_conflicting_vat_or_paid_gives_no_suggestion})
