#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_gaps/tests/costs_gaps_kit.h"

static void seed_order_crew(uint32_t *crew_a, uint32_t *crew_b) {
    *crew_a = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    *crew_b = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_position(*crew_a, 1, GAPS_SINCE);
    (void)gaps_position(*crew_b, 2, GAPS_SINCE);
    (void)gaps_rate_from(*crew_a, GAPS_SINCE, 5000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_rate_from(*crew_b, GAPS_SINCE, 4000, MONEY_COSTS_WEEKDAYS_ALL);
}

static void seed_order_nights(uint32_t crew_a, uint32_t crew_b, uint32_t line_a) {
    gaps_event(1, GAPS_JAN + 1, 1);
    gaps_event(2, GAPS_JAN + 4, 2);
    gaps_event(3, GAPS_JAN + 7, 1);
    (void)gaps_entry((gaps_said){.line = crew_b, .day = GAPS_JAN + 1, .cents = 100});
    (void)gaps_entry((gaps_said){.line = crew_b, .day = GAPS_JAN + 7, .cents = 100});
    (void)gaps_entry((gaps_said){.line = crew_a, .day = GAPS_JAN + 4, .cents = 100});
    (void)gaps_entry((gaps_said){.line = line_a, .day = GAPS_JAN + 7, .cents = 100});
}

static void t_order_most_nights_then_crew_by_day_then_line_then_bills(ctest_t *test) {
    uint32_t crew_a;
    uint32_t crew_b;
    uint32_t line_a;
    const costs_gaps *gaps;
    gaps_kit_reset();
    seed_order_crew(&crew_a, &crew_b);
    line_a = gaps_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_rate_from(line_a, GAPS_SINCE, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    (void)gaps_line(MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST, GAPS_SINCE);
    seed_order_nights(crew_a, crew_b, line_a);
    gaps = gaps_run(GAPS_JAN, GAPS_JAN + 15);
    CHECK_EQ_U64(test, gaps->count, 4);
    CHECK_EQ_STR(test, gaps->gap[0].key, "crew-02");
    CHECK_EQ_STR(test, gaps->gap[1].key, "line-3");
    CHECK_EQ_STR(test, gaps->gap[2].key, "crew-05");
    CHECK_EQ_STR(test, gaps->gap[3].key, "bill-4");
}

static void t_more_than_64_gaps_counts_left_out(ctest_t *test) {
    const costs_gaps *gaps;
    gaps_kit_reset();
    for (uint32_t index = 0; index < 20; index++) {
        uint32_t line = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
        if (index == 0) (void)gaps_position(line, 1, GAPS_SINCE);
        (void)gaps_rate_from(line, GAPS_SINCE, 1000, MONEY_COSTS_WEEKDAYS_ALL);
    }
    for (uint32_t index = 20; index < COSTS_LINES_CAP; index++) {
        (void)gaps_line(MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST, GAPS_SINCE);
    }
    for (uint8_t day = 0; day < 25; day++) {
        gaps_event((uint8_t)(day + 1u), GAPS_JAN + day, (uint8_t)(day + 1u));
    }
    gaps = gaps_run(GAPS_JAN, GAPS_LAST_JAN + 1);
    CHECK_EQ_U64(test, gaps->count, COSTS_GAPS_MAX);
    CHECK_EQ_U64(test, gaps->left_out, 27);
    CHECK_EQ_STR(test, gaps->gap[0].key, "line-2");
    CHECK_EQ_STR(test, gaps->gap[19].key, "crew-01");
    CHECK_EQ_STR(test, gaps->gap[43].key, "crew-25");
    CHECK_EQ_STR(test, gaps->gap[44].key, "line-2-25");
    CHECK_EQ_STR(test, gaps->gap[62].key, "line-20-25");
    CHECK_EQ_STR(test, gaps->gap[63].key, "bill-21");
}

static void t_invalid_month_and_future_month_are_empty(ctest_t *test) {
    const costs_gaps *gaps;
    gaps_kit_reset();
    (void)gaps_line(MONEY_COSTS_PER_MONTH, MONEY_COSTS_IS_COST, GAPS_SINCE);
    gaps = gaps_run(GAPS_JAN + 1, GAPS_JAN + 10);
    CHECK_EQ_U64(test, gaps->count, 0);
    gaps = gaps_run(GAPS_JAN, GAPS_JAN - 1);
    CHECK_EQ_U64(test, gaps->count, 0);
    CHECK(test, gaps_get(gaps, "bill-1") == NULL);
    CHECK(test, costs_gaps_named(gaps, core_str_from_cstr("")) == NULL);
    CHECK(test, costs_gaps_named(NULL, core_str_from_cstr("bill-1")) == NULL);
}

CTEST_SUITE("costs_gaps_order",
            {"order_most_nights_then_crew_by_day_then_line_then_bills",
             t_order_most_nights_then_crew_by_day_then_line_then_bills},
            {"more_than_64_gaps_counts_left_out", t_more_than_64_gaps_counts_left_out},
            {"invalid_month_and_future_month_are_empty", t_invalid_month_and_future_month_are_empty})
