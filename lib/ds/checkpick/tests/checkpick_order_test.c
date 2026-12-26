#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/checkpick/checkpick.h"
#include "lib/ds/checkpick/tests/checkpick_kit.h"

enum { FEW = 4, STEP = 1597, KINDS = 4 };

static checkpick_check g_checks[CHECKPICK_MOST];
static bool g_seen[CHECKPICK_MOST];

static void fill(uint32_t chance, uint32_t expected_ms) {
    for (uint32_t row = 0; row < FEW; row++) {
        g_checks[row] = checkpick_kit_check(FEW - row, CHECKRULE_ALWAYS, expected_ms);
        g_checks[row].chance = chance;
    }
}

static bool order_is(uint32_t first, uint32_t second, uint32_t third, uint32_t fourth) {
    const checkpick_pick *picks = checkpick_kit_choose(g_checks, FEW, 0, 0)->picks;
    return picks[0].row == first && picks[1].row == second && picks[2].row == third && picks[3].row == fourth;
}

static void t_most_said_per_second_goes_first(ctest_t *test) {
    fill(100, 100);
    g_checks[0].expected_ms = 101;
    g_checks[2].expected_ms = 99;
    g_checks[3].chance = 102;
    CHECK(test, order_is(3, 2, 1, 0));
    g_checks[1].chance = 1000000;
    g_checks[1].expected_ms = UINT32_MAX;
    g_checks[2].chance = 900000;
    g_checks[2].expected_ms = UINT32_MAX - 1;
    CHECK(test, order_is(3, 0, 1, 2));
}

static void t_equal_ones_go_by_number(ctest_t *test) {
    fill(100, 100);
    CHECK(test, order_is(3, 2, 1, 0));
    g_checks[0].number = UINT64_MAX;
    g_checks[2].number = UINT64_MAX - 1;
    g_checks[3].chance = 200;
    g_checks[3].expected_ms = 200;
    CHECK(test, order_is(3, 1, 2, 0));
    for (uint32_t row = 0; row < FEW; row++) g_checks[row].number = 7;
    CHECK(test, order_is(0, 1, 2, 3));
}

static void t_a_chance_that_is_not_known_may_say_anything(ctest_t *test) {
    fill(999999, 100);
    g_checks[1].chance = 0;
    CHECK(test, order_is(1, 3, 2, 0));
    g_checks[1].chance = UINT32_MAX;
    g_checks[2].chance = 0;
    CHECK(test, order_is(2, 1, 3, 0));
}

static void t_a_time_that_is_not_known_goes_last(ctest_t *test) {
    fill(1, UINT32_MAX);
    g_checks[3].expected_ms = 0;
    g_checks[3].chance = 0;
    CHECK(test, order_is(2, 1, 0, 3));
    CHECK_EQ_U64(test, checkpick_kit_choose(g_checks, FEW, 0, 0)->expected_ms, 3 * (uint64_t)UINT32_MAX);
    g_checks[1].expected_ms = 0;
    CHECK(test, order_is(2, 0, 3, 1));
}

static uint32_t kind_of(checkpick_reason reason) {
    if (reason == CHECKPICK_ALWAYS || reason == CHECKPICK_DRAWN) return 0;
    return reason == CHECKPICK_TRIAL ? 1 : 2;
}

static bool stands_right(checkpick_pick left, checkpick_pick right) {
    const checkpick_check *one = &g_checks[left.row];
    const checkpick_check *other = &g_checks[right.row];
    uint64_t one_says = (uint64_t)one->chance * other->expected_ms;
    uint64_t other_says = (uint64_t)other->chance * one->expected_ms;
    if (kind_of(left.reason) != kind_of(right.reason)) return kind_of(left.reason) < kind_of(right.reason);
    return one_says != other_says ? one_says > other_says : one->number < other->number;
}

static void t_4096_checks_are_in_order_and_named_once(ctest_t *test) {
    const checkpick_answer *answer = NULL;
    uint32_t picked = 0;
    for (uint32_t row = 0; row < CHECKPICK_MOST; row++) {
        uint32_t mixed = row * STEP % CHECKPICK_MOST;
        g_checks[row] = checkpick_kit_check(mixed, (checkrule_state)(CHECKRULE_TRIAL + row % KINDS), mixed % 61 + 1);
        g_checks[row].chance = mixed % 53 + 1;
    }
    answer = checkpick_kit_choose(g_checks, CHECKPICK_MOST, 50000, 1);
    for (uint32_t place = 0; place < CHECKPICK_MOST; place++) {
        checkpick_pick pick = answer->picks[place];
        CHECK(test, !g_seen[pick.row]);
        CHECK(test, place == 0 || stands_right(answer->picks[place - 1], pick));
        g_seen[pick.row] = true;
        picked += kind_of(pick.reason) < 2 ? 1u : 0u;
    }
    CHECK_EQ_U64(test, answer->picked, picked);
    CHECK_EQ_U64(test, answer->left_out, CHECKPICK_MOST - picked);
}

CTEST_SUITE("checkpick_order",
            {"most_said_per_second_goes_first", t_most_said_per_second_goes_first},
            {"equal_ones_go_by_number", t_equal_ones_go_by_number},
            {"a_chance_that_is_not_known_may_say_anything", t_a_chance_that_is_not_known_may_say_anything},
            {"a_time_that_is_not_known_goes_last", t_a_time_that_is_not_known_goes_last},
            {"4096_checks_are_in_order_and_named_once", t_4096_checks_are_in_order_and_named_once})
