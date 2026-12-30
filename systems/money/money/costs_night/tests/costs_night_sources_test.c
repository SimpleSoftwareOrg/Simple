#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/money/costs_night/tests/costs_night_kit.h"

static uint32_t a_bar_line(void) {
    uint32_t line;
    costs_night_kit_reset();
    line = costs_night_kit_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    (void)kit_rate(line, 5000, 0);
    (void)kit_position(line, KIT_BAR);
    kit_event(1, KIT_DAY, 1);
    kit_shift(1, KIT_BAR, 1, 5000);
    kit_shift(1, KIT_BAR, 2, 5000);
    return line;
}

static void t_an_entry_takes_the_place_of_the_shift_list(ctest_t *test) {
    uint32_t line = a_bar_line();
    const costs_night *night;
    (void)kit_entry((kit_said){line, KIT_DAY, 0, 0, MONEY_COSTS_ENTRY_ESTIMATED, 7000});
    night = kit_reckon(KIT_DAY);
    CHECK_EQ_I64(test, costs_night_kit_row(night, line)->cents, 7000);
    CHECK_EQ_U64(test, costs_night_kit_row(night, line)->from, COSTS_FROM_ENTRY);
    CHECK(test, costs_night_kit_row(night, line)->estimated);
    CHECK_EQ_U64(test, night->n_estimated, 1);
}

static void t_a_second_payee_alone_leaves_the_first_not_known(ctest_t *test) {
    uint32_t line = a_bar_line();
    const costs_night *night;
    costs_night_place places[4];
    (void)kit_entry((kit_said){line, KIT_DAY, 0, 1, MONEY_COSTS_ENTRY_REAL, 900});
    night = kit_reckon(KIT_DAY);
    CHECK(test, !costs_night_kit_row(night, line)->known);
    CHECK_EQ_U64(test, costs_night_kit_row(night, line)->why, COSTS_WHY_NOT_KNOWN);
    CHECK_EQ_I64(test, costs_night_kit_row(night, line)->cents, 900);
    CHECK_EQ_U64(test, costs_night_kit_row(night, line)->from, COSTS_NIGHT_FROM_SEVERAL);
    CHECK_EQ_I64(test, night->cost_cents, 900);
    CHECK_EQ_U64(test, kit_places(KIT_DAY, line, places, 4), 2);
    CHECK_EQ_U64(test, places[0].part, 0);
    CHECK_EQ_U64(test, places[0].source.from, COSTS_FROM_UNKNOWN);
    CHECK_EQ_U64(test, places[1].part, 1);
    CHECK_EQ_I64(test, places[1].source.cents, 900);
    CHECK_EQ_U64(test, kit_places(KIT_DAY, line, NULL, 0), 2);
    CHECK_EQ_U64(test, kit_places(KIT_DAY, 9, places, 4), 0);
}

static void t_a_monthly_pay_costs_nothing_beside_the_shift_list(ctest_t *test) {
    uint32_t line = a_bar_line();
    const costs_night *night;
    kit_salaried(1);
    kit_salaried(2);
    night = kit_reckon(KIT_DAY);
    CHECK_EQ_U64(test, night->n_rows, 1);
    CHECK_EQ_I64(test, costs_night_kit_row(night, line)->cents, 0);
    CHECK(test, costs_night_kit_row(night, line)->known);
}

static void t_an_empty_place_is_nobody_and_nothing_is_no_row(ctest_t *test) {
    const costs_night *night;
    costs_night_kit_reset();
    (void)costs_night_kit_line(MONEY_COSTS_PER_PERSON_NIGHT, MONEY_COSTS_IS_COST);
    kit_event(1, KIT_DAY, 1);
    kit_shift(1, KIT_UNNAMED, 0, 100);
    night = kit_reckon(KIT_DAY);
    CHECK(test, night->has_lines);
    CHECK_EQ_U64(test, night->n_rows, 0);
    CHECK_EQ_U64(test, night->n_loose, 0);
}

CTEST_SUITE("costs_night_sources",
            {"an_entry_takes_the_place_of_the_shift_list", t_an_entry_takes_the_place_of_the_shift_list},
            {"a_second_payee_alone_leaves_the_first_not_known", t_a_second_payee_alone_leaves_the_first_not_known},
            {"a_monthly_pay_costs_nothing_beside_the_shift_list", t_a_monthly_pay_costs_nothing_beside_the_shift_list},
            {"an_empty_place_is_nobody_and_nothing_is_no_row", t_an_empty_place_is_nobody_and_nothing_is_no_row})
