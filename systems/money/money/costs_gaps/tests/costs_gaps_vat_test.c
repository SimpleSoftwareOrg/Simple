#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_gaps/tests/costs_gaps_kit.h"

static void t_none_days_all_ends_earlier_vat(ctest_t *test) {
    uint32_t line;
    uint16_t vat = 99u;
    uint8_t paid = 99u;
    costs_fit_ask ask;
    const costs_gaps *gaps;
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(line, GAPS_JAN, 10000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_book.rate[0].said.vat = 2000u;
    (void)gaps_rate_from(line, GAPS_JAN + 4, 0, 0);
    gaps_book.rate[1].said.none_days = MONEY_COSTS_WEEKDAYS_ALL;
    gaps_event(1u, GAPS_JAN + 9, 1u);
    ask = (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = line,
                          .day = GAPS_JAN + 9, .month_last = GAPS_LAST_JAN};
    gaps = gaps_run(GAPS_JAN, GAPS_FEB);
    CHECK(test, !costs_gaps_vat_of(&ask, &vat, &paid));
    CHECK(test, gaps->count == 1u && !gaps->gap[0].vat_known);
}

static void t_none_days_all_keeps_later_rate_vat(ctest_t *test) {
    uint32_t line;
    uint16_t vat = 0u;
    uint8_t paid = 0u;
    costs_fit_ask ask;
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(line, GAPS_JAN, 10000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_book.rate[0].said.vat = 2000u;
    (void)gaps_rate_from(line, GAPS_JAN + 4, 0, 0);
    gaps_book.rate[1].said.none_days = MONEY_COSTS_WEEKDAYS_ALL;
    (void)gaps_rate_from(line, GAPS_JAN + 15, 5000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_book.rate[2].said.vat = 900u;
    gaps_event(1u, GAPS_JAN + 9, 1u);
    ask = (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = line,
                          .day = GAPS_JAN + 9, .month_last = GAPS_LAST_JAN};
    CHECK(test, costs_gaps_vat_of(&ask, &vat, &paid));
    CHECK_EQ_U64(test, vat, 900u);
}

static bool vat_known_after_general(uint8_t state, uint8_t none_days) {
    uint32_t line;
    uint16_t vat = 0u;
    uint8_t paid = 0u;
    costs_fit_ask ask;
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    gaps_rate_series(gaps_rate_from(line, GAPS_JAN, 10000, MONEY_COSTS_WEEKDAYS_ALL), 1u);
    gaps_book.rate[0].said.vat = 2000u;
    (void)gaps_rate_from(line, GAPS_JAN + 4, 0, 0);
    gaps_book.rate[1].said.state = state;
    gaps_book.rate[1].said.none_days = none_days;
    gaps_rate_series(gaps_rate_from(line, GAPS_JAN + 15, 5000, MONEY_COSTS_WEEKDAYS_ALL), 2u);
    gaps_event(1u, GAPS_JAN + 9, 3u);
    ask = (costs_fit_ask){.book = &gaps_book, .venue = &gaps_venue, .line = line,
                          .day = GAPS_JAN + 9, .month_last = GAPS_LAST_JAN};
    return costs_gaps_vat_of(&ask, &vat, &paid) || costs_gaps_all_rates_zero_vat(&gaps_book, line);
}

static void t_general_none_keeps_price_of_a_series(ctest_t *test) {
    CHECK(test, !vat_known_after_general(MONEY_COSTS_RATE_IS_SET, MONEY_COSTS_WEEKDAYS_ALL));
    CHECK(test, vat_known_after_general(MONEY_COSTS_RATE_IS_ENDED, 0u));
}

static void t_per_event_mixed_later_usual_keeps_silent_gap(ctest_t *test) {
    uint32_t line;
    const costs_gaps *gaps;
    const costs_gap *gap;
    gaps_kit_reset();
    line = gaps_line(MONEY_COSTS_PER_PERSON_EVENT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    gaps_usual_series(gaps_usual_from(line, GAPS_JAN + 20, 8u, MONEY_COSTS_WEEKDAYS_ALL), 3u);
    gaps_event(1u, GAPS_JAN + 6, 3u);
    gaps_event(2u, GAPS_JAN + 6, 2u);
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 25);
    gap = gaps_get(gaps, "line-1");
    CHECK_EQ_U64(test, gaps->count, 1u);
    CHECK(test, gap != NULL && !gap->suggested && !gap->priced);
}

CTEST_SUITE("costs_gaps_vat",
            {"none_days_all_ends_earlier_vat", t_none_days_all_ends_earlier_vat},
            {"none_days_all_keeps_later_rate_vat", t_none_days_all_keeps_later_rate_vat},
            {"general_none_keeps_price_of_a_series", t_general_none_keeps_price_of_a_series},
            {"per_event_mixed_later_usual_keeps_silent_gap", t_per_event_mixed_later_usual_keeps_silent_gap})
