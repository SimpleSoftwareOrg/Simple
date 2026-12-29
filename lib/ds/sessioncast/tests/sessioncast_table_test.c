#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/sessioncast/tests/sessioncast_kit.h"

enum { ROLES = 1000, ROWS_OF_ONE = 3 };

static sessioncast_who who_of(uint32_t role) {
    sessioncast_who who = sessioncast_kit_who(SESSIONCAST_KIT_LINES);
    who.role = role;
    return who;
}

static uint32_t add_three(uint32_t role, uint32_t value) {
    uint32_t pushed_out = 0;
    for (uint32_t index = 0; index < 3; index++) {
        pushed_out += sessioncast_kit_add(who_of(role), sessioncast_kit_all(value), false) ? 1u : 0u;
    }
    return pushed_out;
}

static sessioncast_forecast time_of(uint32_t role) {
    return sessioncast_kit_ask(who_of(role), sessioncast_kit_all(DEMAND_UNKNOWN)).of[SESSIONCAST_TIME_MS];
}

static void t_a_full_table_drops_the_longest_unused_rows(ctest_t *test) {
    sessioncast_kit_begin(2 * ROWS_OF_ONE);
    CHECK_EQ_U64(test, add_three(1, 10) + add_three(2, 20) + add_three(1, 10), 0);
    CHECK_EQ_U64(test, add_three(3, 30), 1);
    CHECK_EQ_U64(test, time_of(1).from, SESSIONCAST_FROM_SIZE);
    CHECK_EQ_U64(test, time_of(2).from, SESSIONCAST_FROM_NOTHING);
    CHECK_EQ_U64(test, time_of(3).middle, 30);
    CHECK_EQ_U64(test, sessioncast_kit_used_rows(), 2 * ROWS_OF_ONE);
    CHECK(test, sessioncast_kit_outside_untouched());
}

static void t_a_new_row_keeps_nothing_of_the_old_one(ctest_t *test) {
    sessioncast_kit_begin(ROWS_OF_ONE);
    add_three(1, 10);
    (void)sessioncast_kit_add(who_of(1), sessioncast_kit_all(900), true);
    (void)sessioncast_kit_add(who_of(2), sessioncast_kit_all(20), false);
    CHECK_EQ_U64(test, time_of(2).careful, DEMAND_UNKNOWN);
    add_three(2, 20);
    CHECK_EQ_U64(test, time_of(2).careful, 20);
    CHECK_EQ_U64(test, time_of(2).runs, 4);
    CHECK(test, sessioncast_kit_outside_untouched());
}

static void t_an_empty_row_goes_before_one_used_at_zero(ctest_t *test) {
    sessioncast_end end = {.who = who_of(1), .ended_at = 0, .used = sessioncast_kit_all(5)};
    for (uint32_t index = 0; index <= ROWS_OF_ONE; index++) {
        static sessioncast_row copy[1 + ROWS_OF_ONE];
        memset(copy, 0, sizeof copy);
        copy[index].key.width = SESSIONCAST_FROM_ROLE;
        copy[index].key.role = 2;
        CHECK(test, !sessioncast_add(copy, 1 + ROWS_OF_ONE, &end));
    }
}

static void t_a_large_table_stays_inside_its_rows(ctest_t *test) {
    sessioncast_kit_begin(SESSIONCAST_KIT_ROWS);
    for (uint32_t role = 0; role < ROLES; role++) add_three(role, role);
    CHECK_EQ_U64(test, time_of(ROLES - 1).middle, ROLES - 1);
    CHECK_EQ_U64(test, time_of(ROLES - 1).from, SESSIONCAST_FROM_SIZE);
    CHECK_EQ_U64(test, time_of(0).from, SESSIONCAST_FROM_NOTHING);
    CHECK(test, sessioncast_kit_used_rows() > SESSIONCAST_KIT_ROWS - SESSIONCAST_KIT_ROWS / 8);
    CHECK(test, sessioncast_kit_outside_untouched());
}

static void t_a_table_without_rows_learns_nothing(ctest_t *test) {
    sessioncast_kit_begin(0);
    CHECK_EQ_U64(test, add_three(1, 10), 0);
    CHECK_EQ_U64(test, time_of(1).from, SESSIONCAST_FROM_NOTHING);
    CHECK(test, sessioncast_kit_outside_untouched());
}

CTEST_SUITE("sessioncast_table",
            {"a_full_table_drops_the_longest_unused_rows", t_a_full_table_drops_the_longest_unused_rows},
            {"a_new_row_keeps_nothing_of_the_old_one", t_a_new_row_keeps_nothing_of_the_old_one},
            {"an_empty_row_goes_before_one_used_at_zero", t_an_empty_row_goes_before_one_used_at_zero},
            {"a_large_table_stays_inside_its_rows", t_a_large_table_stays_inside_its_rows},
            {"a_table_without_rows_learns_nothing", t_a_table_without_rows_learns_nothing})
