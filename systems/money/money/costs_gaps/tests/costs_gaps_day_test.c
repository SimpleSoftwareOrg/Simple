#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_gaps/tests/costs_gaps_kit.h"

static void mark_day(int32_t day, uint8_t state) {
    gaps_book.days[0] = (uint16_t)((uint32_t)(day - MONEY_COSTS_DAYS_FIRST) * 2u +
                                   (state == MONEY_COSTS_DAY_IS_NIGHT ? 1u : 0u));
    gaps_book.n_days = state == 0 ? 0 : 1;
}

static uint32_t setup_open_scene(void) {
    uint32_t crew;
    uint32_t music;
    gaps_kit_reset();
    crew = gaps_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    music = gaps_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST, GAPS_SINCE);
    (void)gaps_position(crew, 1, GAPS_SINCE);
    gaps_rate_add(crew, GAPS_SINCE, 5000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_rate_add(music, GAPS_SINCE, 8000, MONEY_COSTS_WEEKDAYS_ALL);
    gaps_sale(GAPS_JAN + 2, 1600);
    return music;
}

static void t_open_and_till_days_have_no_gaps_but_night_and_entered_do(ctest_t *test) {
    uint32_t music = setup_open_scene();
    const costs_gaps *gaps = gaps_run(GAPS_JAN, GAPS_FEB);
    CHECK_EQ_U64(test, gaps->count, 0);
    mark_day(GAPS_JAN + 2, MONEY_COSTS_DAY_IS_TILL);
    gaps = gaps_run(GAPS_JAN, GAPS_FEB);
    CHECK_EQ_U64(test, gaps->count, 0);
    mark_day(GAPS_JAN + 2, MONEY_COSTS_DAY_IS_NIGHT);
    gaps = gaps_run(GAPS_JAN, GAPS_FEB);
    CHECK(test, gaps_get(gaps, "crew-03") != NULL);
    mark_day(GAPS_JAN + 2, 0);
    (void)gaps_entry((gaps_said){music, GAPS_JAN + 2, 0, 0, MONEY_COSTS_ENTRY_REAL, 8000, 0});
    gaps = gaps_run(GAPS_JAN, GAPS_FEB);
    CHECK(test, gaps_get(gaps, "crew-03") != NULL);
}

CTEST_SUITE("costs_gaps_day",
            {"open_and_till_days_have_no_gaps_but_night_and_entered_do",
             t_open_and_till_days_have_no_gaps_but_night_and_entered_do})
