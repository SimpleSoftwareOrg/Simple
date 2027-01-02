#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_month/tests/costs_month_kit.h"

static void mark_till_day(int32_t day) {
    kit_book.days[0] = (uint16_t)((uint32_t)(day - MONEY_COSTS_DAYS_FIRST) * 2u);
    kit_book.n_days = 1;
}

static uint32_t add_usual_crew(uint32_t line, uint32_t people) {
    money_costs_usual_set usual = {.fact = kit_book.last_fact + 1, .line = line, .since_day = KIT_SINCE,
                                   .number = people * MONEY_COSTS_QUARTERS, .days = MONEY_COSTS_WEEKDAYS_ALL,
                                   .state = MONEY_COSTS_USUAL_IS_SET};
    kit_book.usual[kit_book.n_usual] = usual;
    kit_book.n_usual++;
    kit_book.last_fact = usual.fact;
    return usual.fact;
}

static void setup_till_scene(int32_t day) {
    uint32_t night_line;
    uint32_t crew_line;
    uint32_t hour_line;
    kit_month_reset();
    (void)kit_vat(0, 0, MONEY_COSTS_INCOME_ALL);
    night_line = costs_night_kit_line(MONEY_COSTS_PER_NIGHT, MONEY_COSTS_IS_COST);
    crew_line = costs_night_kit_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    hour_line = costs_night_kit_line(MONEY_COSTS_PER_HOUR, MONEY_COSTS_IS_COST);
    (void)kit_rate(night_line, 4000, 0);
    (void)kit_rate(crew_line, 3000, 0);
    (void)kit_rate(hour_line, 1500, 0);
    (void)add_usual_crew(crew_line, 2);
    kit_sales(day, 1600, 0, 0);
    kit_sales_state.nights[0].source = MONEY_SOURCE_RECEIPTS;
    kit_sales_state.nights[0].tip_cents = 200;
    kit_sales_state.taken_up_to_utc = (int64_t)(day + 2) * MONEY_DAY_SECONDS;
}

static void t_till_day_counts_income_without_costs_or_gaps(ctest_t *test) {
    const costs_month *month;
    setup_till_scene(KIT_JANUARY + 2);
    mark_till_day(KIT_JANUARY + 2);
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK_EQ_U64(test, month->n_nights, 1);
    CHECK(test, !month->night[0].took_place);
    CHECK(test, month->night[0].only_till);
    CHECK(test, month->night[0].final);
    CHECK_EQ_U64(test, month->n_with_income, 0);
    CHECK_EQ_U64(test, month->n_tips_known, 0);
    CHECK_EQ_I64(test, month->gross_cents, 1600);
    CHECK_EQ_I64(test, month->net_cents, 1600);
    CHECK_EQ_I64(test, month->tip_cents, 200);
    CHECK_EQ_I64(test, month->night_cents, 0);
    CHECK_EQ_U64(test, month->n_incomplete, 0);
    CHECK_EQ_U64(test, month->n_tips_unknown, 0);
    CHECK_EQ_U64(test, month->gaps, 0);
}

static void t_till_day_keeps_real_entry_and_drops_estimate(ctest_t *test) {
    const costs_month *month;
    setup_till_scene(KIT_JANUARY + 3);
    mark_till_day(KIT_JANUARY + 3);
    (void)kit_entry((kit_said){1, KIT_JANUARY + 3, 0, 0, MONEY_COSTS_ENTRY_ESTIMATED, 500});
    (void)kit_entry((kit_said){1, KIT_JANUARY + 3, 0, 1, MONEY_COSTS_ENTRY_REAL, 750});
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK_EQ_U64(test, month->n_nights, 1);
    CHECK(test, !month->night[0].took_place);
    CHECK(test, month->night[0].only_till);
    CHECK_EQ_I64(test, month->night_cents, 750);
    CHECK_EQ_U64(test, month->n_incomplete, 0);
    CHECK_EQ_U64(test, month->gaps, 0);
}

static void t_till_day_with_totals_stays_out_of_tip_night_counts(ctest_t *test) {
    const costs_month *month;
    setup_till_scene(KIT_JANUARY + 5);
    mark_till_day(KIT_JANUARY + 5);
    kit_sales_state.nights[0].source = MONEY_SOURCE_TOTALS;
    kit_sales_state.nights[0].tip_cents = 0;
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK_EQ_U64(test, month->n_nights, 1);
    CHECK_EQ_U64(test, month->n_with_income, 0);
    CHECK_EQ_U64(test, month->n_tips_known, 0);
    CHECK_EQ_U64(test, month->n_tips_unknown, 0);
    CHECK_EQ_I64(test, month->gross_cents, 1600);
}

static void t_open_day_stays_a_night_with_missing_costs_in_month(ctest_t *test) {
    const costs_month *month;
    setup_till_scene(KIT_JANUARY + 4);
    month = kit_month(KIT_JANUARY, KIT_MARCH);
    CHECK_EQ_U64(test, month->n_nights, 1);
    CHECK(test, month->night[0].took_place);
    CHECK(test, !month->night[0].only_till);
    CHECK_EQ_I64(test, month->gross_cents, 1600);
    CHECK_EQ_I64(test, month->night_cents, 10000);
    CHECK(test, month->night[0].missing != 0);
    CHECK((test), (month->gaps & COSTS_MONTH_GAP_NIGHT_COST) != 0);
}

CTEST_SUITE("costs_month_day",
            {"till_day_counts_income_without_costs_or_gaps", t_till_day_counts_income_without_costs_or_gaps},
            {"till_day_keeps_real_entry_and_drops_estimate", t_till_day_keeps_real_entry_and_drops_estimate},
            {"till_day_with_totals_stays_out_of_tip_night_counts", t_till_day_with_totals_stays_out_of_tip_night_counts},
            {"open_day_stays_a_night_with_missing_costs_in_month", t_open_day_stays_a_night_with_missing_costs_in_month})
