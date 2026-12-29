#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/landline/landline.h"
#include "lib/ds/landrule/landrule.h"
#include "lib/ds/landrule/tests/landrule_kit.h"

enum { RED = 200, NOW = 300, STACK = 5 };

static landline g_line;

static void joins(ctest_t *test, uint32_t seat, uint16_t repair, bool alone) {
    CHECK_EQ_U64(test, rulekit_join_as(&g_line, seat, repair, alone), LANDLINE_APPLIED);
}

static void begin_with_alone(ctest_t *test, uint32_t count, uint32_t first, uint32_t last) {
    CHECK(test, rulekit_begin(&g_line, 0));
    for (uint32_t seat = 1; seat <= count; seat++) joins(test, seat, LANDLINE_USUAL, seat >= first && seat <= last);
}

static void nothing(ctest_t *test) {
    CHECK_EQ_U64(test, landrule_next_build(&g_line, NOW).step, LANDRULE_NOTHING);
}

static void waits(ctest_t *test, landrule_reason reason) {
    landrule_landing landing = landrule_may_land(&g_line);
    CHECK_EQ_U64(test, landing.reason, reason);
    CHECK_EQ_U64(test, landing.depth, 0);
}

static uint32_t starts(ctest_t *test, uint32_t depth) {
    landrule_build next = landrule_next_build(&g_line, NOW);
    CHECK_EQ_U64(test, next.step, LANDRULE_START);
    CHECK_EQ_U64(test, next.depth, depth);
    CHECK_EQ_U64(test, next.digest, landline_digest(&g_line, depth));
    CHECK_EQ_U64(test, rulekit_start(&g_line, g_line.newest_build + 1u, depth, NOW), LANDLINE_APPLIED);
    return g_line.newest_build;
}

static void lands(ctest_t *test, uint32_t depth) {
    landrule_landing landing = landrule_may_land(&g_line);
    CHECK_EQ_U64(test, landing.reason, LANDRULE_LANDS);
    CHECK_EQ_U64(test, landing.depth, depth);
    CHECK_EQ_U64(test, rulekit_land(&g_line, depth), LANDLINE_APPLIED);
}

static void only_stack_is(ctest_t *test, uint32_t depth) {
    uint32_t build = starts(test, depth);
    nothing(test);
    CHECK_EQ_U64(test, rulekit_end(&g_line, build, LANDLINE_DONE, 0), LANDLINE_APPLIED);
    nothing(test);
    lands(test, depth);
}

static void stacks_are(ctest_t *test, const uint32_t *depths, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) only_stack_is(test, depths[index]);
    CHECK_EQ_U64(test, g_line.count, 0);
}

static void t_a_change_of_the_judge_is_built_alone(ctest_t *test) {
    begin_with_alone(test, STACK, 1, 1);
    stacks_are(test, (const uint32_t[]){1, 4}, 2);
    begin_with_alone(test, STACK, 3, 3);
    stacks_are(test, (const uint32_t[]){2, 1, 2}, 3);
    begin_with_alone(test, STACK, STACK, STACK);
    stacks_are(test, (const uint32_t[]){4, 1}, 2);
    begin_with_alone(test, STACK, 2, 3);
    stacks_are(test, (const uint32_t[]){1, 1, 1, 2}, 4);
}

static void t_a_longer_stack_ends_in_front_of_it(ctest_t *test) {
    begin_with_alone(test, 12, 11, 11);
    starts(test, 4);
    starts(test, 8);
    (void)rulekit_end(&g_line, starts(test, 10), LANDLINE_DONE, 0);
    nothing(test);
    lands(test, 10);
    starts(test, 1);
}

static void t_what_stands_behind_waits_until_it_left(ctest_t *test) {
    begin_with_alone(test, STACK, 1, 1);
    (void)rulekit_end(&g_line, starts(test, 1), LANDLINE_DONE, 1);
    nothing(test);
    waits(test, LANDRULE_RED_OPEN);
    CHECK_EQ_U64(test, rulekit_leave(&g_line, 1), LANDLINE_APPLIED);
    only_stack_is(test, 4);
}

static void t_a_green_stack_with_it_and_another_one_does_not_land(ctest_t *test) {
    begin_with_alone(test, STACK, 1, 1);
    CHECK_EQ_U64(test, rulekit_green(&g_line, 1, 2, NOW), LANDLINE_APPLIED);
    waits(test, LANDRULE_NO_BUILD);
    begin_with_alone(test, STACK, 3, 3);
    CHECK_EQ_U64(test, rulekit_green(&g_line, 1, 3, NOW), LANDLINE_APPLIED);
    waits(test, LANDRULE_NO_BUILD);
    CHECK_EQ_U64(test, rulekit_green(&g_line, 2, 2, NOW), LANDLINE_APPLIED);
    lands(test, 2);
}

static void t_a_held_change_that_is_alone_blocks_nobody(ctest_t *test) {
    begin_with_alone(test, STACK, 2, 2);
    CHECK_EQ_U64(test, rulekit_hold(&g_line, 2, 1), LANDLINE_APPLIED);
    stacks_are(test, (const uint32_t[]){4, 1}, 2);
}

static void t_a_repair_that_is_alone_is_built_alone_while_main_is_red(ctest_t *test) {
    CHECK(test, rulekit_begin(&g_line, 1));
    for (uint32_t seat = 2; seat <= 5; seat++) joins(test, seat, LANDLINE_REPAIR_OF_LATEST, seat == 4);
    CHECK_EQ_U64(test, rulekit_main_red(&g_line, KIT_CHECK, RED), LANDLINE_APPLIED);
    only_stack_is(test, 2);
    CHECK_EQ_U64(test, rulekit_main_red(&g_line, KIT_CHECK, RED), LANDLINE_APPLIED);
    only_stack_is(test, 1);
    CHECK_EQ_U64(test, rulekit_main_red(&g_line, KIT_CHECK, RED), LANDLINE_APPLIED);
    only_stack_is(test, 1);
    CHECK_EQ_U64(test, g_line.changes[0].seat, 1);
}

static void t_a_production_repair_counts_as_a_repair_while_main_is_red(ctest_t *test) {
    CHECK(test, rulekit_begin(&g_line, STACK));
    CHECK_EQ_U64(test, rulekit_main_red(&g_line, KIT_CHECK, RED), LANDLINE_APPLIED);
    nothing(test);
    joins(test, STACK + 1, LANDLINE_REPAIR_OF_LATEST, false);
    joins(test, STACK + 2, LANDLINE_REPAIR_FOR_PRODUCTION, false);
    only_stack_is(test, 2);
    CHECK_EQ_U64(test, g_line.count, STACK);
}

CTEST_SUITE("landrule_order", {"a_change_of_the_judge_is_built_alone", t_a_change_of_the_judge_is_built_alone},
            {"a_longer_stack_ends_in_front_of_it", t_a_longer_stack_ends_in_front_of_it},
            {"what_stands_behind_waits_until_it_left", t_what_stands_behind_waits_until_it_left},
            {"a_green_stack_with_it_and_another_one_does_not_land", t_a_green_stack_with_it_and_another_one_does_not_land},
            {"a_held_change_that_is_alone_blocks_nobody", t_a_held_change_that_is_alone_blocks_nobody},
            {"a_repair_that_is_alone_is_built_alone_while_main_is_red", t_a_repair_that_is_alone_is_built_alone_while_main_is_red},
            {"a_production_repair_counts_as_a_repair_while_main_is_red", t_a_production_repair_counts_as_a_repair_while_main_is_red})
