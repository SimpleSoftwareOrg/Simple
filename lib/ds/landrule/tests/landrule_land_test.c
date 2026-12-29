#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landline/landline.h"
#include "lib/ds/landrule/landrule.h"
#include "lib/ds/landrule/tests/landrule_kit.h"

enum { EARLY = 100, RED = 200, LATE = 300, STACK = 6, OTHER_CHECK = 900, MANY_REDS = LANDLINE_NAMED_REDS + 1 };

static landline g_line;

static void lands(ctest_t *test, uint32_t depth) {
    landrule_landing landing = landrule_may_land(&g_line);
    CHECK_EQ_U64(test, landing.reason, LANDRULE_LANDS);
    CHECK_EQ_U64(test, landing.depth, depth);
}

static void waits(ctest_t *test, landrule_reason reason) {
    landrule_landing landing = landrule_may_land(&g_line);
    CHECK_EQ_U64(test, landing.reason, reason);
    CHECK_EQ_U64(test, landing.depth, 0);
}

static void starts(ctest_t *test, uint32_t build, uint32_t depth, uint32_t time_s) {
    landrule_build next = landrule_next_build(&g_line, time_s);
    CHECK_EQ_U64(test, next.step, LANDRULE_START);
    CHECK_EQ_U64(test, next.depth, depth);
    CHECK_EQ_U64(test, rulekit_start(&g_line, build, depth, time_s), LANDLINE_APPLIED);
}

static void t_nothing_lands_without_a_build(ctest_t *test) {
    memset(&g_line, 0, sizeof g_line);
    waits(test, LANDRULE_NO_BUILD);
    (void)rulekit_join(&g_line, 1);
    waits(test, LANDRULE_NO_BUILD);
    CHECK(test, rulekit_begin(&g_line, STACK));
    waits(test, LANDRULE_NO_BUILD);
}

static void t_a_running_build_does_not_land(ctest_t *test) {
    CHECK(test, rulekit_begin(&g_line, STACK));
    (void)rulekit_start(&g_line, 1, 4, EARLY);
    waits(test, LANDRULE_BUILD_RUNS);
    (void)rulekit_end(&g_line, 1, LANDLINE_DONE, 0);
    lands(test, 4);
}

static void t_a_failed_or_void_build_does_not_land(ctest_t *test) {
    CHECK(test, rulekit_begin(&g_line, STACK));
    (void)rulekit_start(&g_line, 1, 4, EARLY);
    (void)rulekit_end(&g_line, 1, LANDLINE_MACHINE_FAILED, 0);
    waits(test, LANDRULE_BUILD_FAILED);
    (void)rulekit_start(&g_line, 2, 4, EARLY);
    (void)rulekit_end(&g_line, 2, LANDLINE_VOID, 0);
    waits(test, LANDRULE_BUILD_FAILED);
}

static void t_a_stack_lands_only_when_every_red_is_cleared(ctest_t *test) {
    CHECK(test, rulekit_begin(&g_line, STACK));
    (void)rulekit_start(&g_line, 1, 4, EARLY);
    (void)rulekit_end(&g_line, 1, LANDLINE_DONE, 2);
    waits(test, LANDRULE_RED_OPEN);
    (void)rulekit_clear(&g_line, 1, KIT_CHECK + 1);
    waits(test, LANDRULE_RED_OPEN);
    (void)rulekit_clear(&g_line, 1, KIT_CHECK);
    lands(test, 4);
}

static void t_more_reds_than_named_ones_do_not_land(ctest_t *test) {
    CHECK(test, rulekit_begin(&g_line, STACK));
    (void)rulekit_start(&g_line, 1, 4, EARLY);
    (void)rulekit_end(&g_line, 1, LANDLINE_DONE, MANY_REDS);
    waits(test, LANDRULE_RED_OPEN);
    for (uint32_t index = 0; index < LANDLINE_NAMED_REDS; index++) (void)rulekit_clear(&g_line, 1, KIT_CHECK + index);
    waits(test, LANDRULE_REDS_UNNAMED);
}

static void ends_seen(ctest_t *test, uint32_t required, uint32_t seen) {
    CHECK(test, rulekit_begin(&g_line, STACK));
    (void)rulekit_start(&g_line, 1, 4, EARLY);
    (void)rulekit_end_seen(&g_line, 1, required, seen);
}

static void t_a_build_that_saw_three_checks_too_few_does_not_land(ctest_t *test) {
    ends_seen(test, KIT_REQUIRED, KIT_REQUIRED - 3);
    waits(test, LANDRULE_CHECKS_DIFFER);
    ends_seen(test, KIT_REQUIRED, KIT_REQUIRED + 1);
    waits(test, LANDRULE_CHECKS_DIFFER);
    ends_seen(test, 1, 1);
    lands(test, 4);
}

static void t_no_check_at_all_is_not_green(ctest_t *test) {
    ends_seen(test, 0, 0);
    waits(test, LANDRULE_CHECKS_DIFFER);
}

static void t_nothing_lands_while_a_landing_is_open(ctest_t *test) {
    CHECK(test, rulekit_begin(&g_line, STACK));
    (void)rulekit_green(&g_line, 1, 4, EARLY);
    (void)rulekit_green(&g_line, 2, STACK, EARLY);
    CHECK_EQ_U64(test, rulekit_open(&g_line, 4), LANDLINE_APPLIED);
    waits(test, LANDRULE_LANDING_OPEN);
}

static void t_a_red_main_lets_only_a_repair_land(ctest_t *test) {
    CHECK(test, rulekit_begin(&g_line, STACK));
    (void)rulekit_green(&g_line, 1, 4, EARLY);
    lands(test, 4);
    (void)rulekit_main_red(&g_line, OTHER_CHECK, RED);
    waits(test, LANDRULE_MAIN_RED);
    (void)rulekit_green(&g_line, 2, 4, LATE);
    waits(test, LANDRULE_MAIN_RED);
    CHECK(test, rulekit_begin(&g_line, STACK));
    (void)rulekit_join_repair(&g_line, STACK + 1);
    (void)rulekit_green(&g_line, 1, 1, EARLY);
    lands(test, 1);
    (void)rulekit_main_red(&g_line, OTHER_CHECK, RED);
    waits(test, LANDRULE_BEFORE_RED);
    (void)rulekit_green(&g_line, 2, 1, LATE);
    lands(test, 1);
}

static void t_a_repair_that_was_green_before_main_went_red_is_built_again(ctest_t *test) {
    CHECK(test, rulekit_begin(&g_line, STACK));
    (void)rulekit_join_repair(&g_line, STACK + 1);
    (void)rulekit_green(&g_line, 1, 1, EARLY);
    (void)rulekit_main_red(&g_line, OTHER_CHECK, RED);
    starts(test, 2, 1, RED);
    (void)rulekit_end(&g_line, 2, LANDLINE_DONE, 0);
    waits(test, LANDRULE_BEFORE_RED);
    starts(test, 3, 1, RED + 1);
    (void)rulekit_end(&g_line, 3, LANDLINE_DONE, 0);
    lands(test, 1);
    (void)rulekit_main_red(&g_line, KIT_CHECK, LATE);
    waits(test, LANDRULE_BEFORE_RED);
}

static void t_a_main_that_is_green_again_lets_all_land(ctest_t *test) {
    CHECK(test, rulekit_begin(&g_line, STACK));
    (void)rulekit_green(&g_line, 1, 4, EARLY);
    (void)rulekit_main_red(&g_line, OTHER_CHECK, RED);
    waits(test, LANDRULE_MAIN_RED);
    (void)rulekit_main_green(&g_line, OTHER_CHECK);
    lands(test, 4);
}

static void t_two_faults_two_repairs(ctest_t *test) {
    CHECK(test, rulekit_begin(&g_line, STACK));
    (void)rulekit_main_red(&g_line, KIT_CHECK, RED);
    (void)rulekit_main_red(&g_line, KIT_CHECK + 1, RED);
    (void)rulekit_join_repair(&g_line, 7);
    (void)rulekit_join_repair(&g_line, 8);
    starts(test, 1, 2, LATE);
    (void)rulekit_end(&g_line, 1, LANDLINE_DONE, 0);
    lands(test, 2);
    CHECK_EQ_U64(test, rulekit_land(&g_line, 2), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.count, STACK);
    CHECK_EQ_U64(test, g_line.mark_count, 0);
    starts(test, 2, 4, LATE);
}

static void t_a_repair_that_mends_nothing_does_not_block_the_next(ctest_t *test) {
    CHECK(test, rulekit_begin(&g_line, STACK));
    (void)rulekit_main_red(&g_line, KIT_CHECK, RED);
    (void)rulekit_join_repair(&g_line, 7);
    starts(test, 1, 1, LATE);
    (void)rulekit_end(&g_line, 1, LANDLINE_DONE, 1);
    waits(test, LANDRULE_RED_OPEN);
    CHECK_EQ_U64(test, landrule_next_build(&g_line, LATE).step, LANDRULE_NOTHING);
    (void)rulekit_join_repair(&g_line, 8);
    starts(test, 2, 2, LATE);
    (void)rulekit_end(&g_line, 2, LANDLINE_DONE, 0);
    lands(test, 2);
}

static void t_the_deepest_green_stack_lands_in_one_step(ctest_t *test) {
    CHECK(test, rulekit_begin(&g_line, STACK));
    (void)rulekit_green(&g_line, 1, 2, EARLY);
    (void)rulekit_green(&g_line, 2, 5, EARLY);
    (void)rulekit_start(&g_line, 3, STACK, EARLY);
    (void)rulekit_end(&g_line, 3, LANDLINE_DONE, 1);
    lands(test, 5);
    CHECK_EQ_U64(test, rulekit_land(&g_line, 2), LANDLINE_APPLIED);
    lands(test, 3);
    CHECK_EQ_U64(test, rulekit_land(&g_line, 3), LANDLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.count, 1);
    waits(test, LANDRULE_RED_OPEN);
}

static void t_a_green_stack_whose_first_change_left_does_not_land(ctest_t *test) {
    CHECK(test, rulekit_begin(&g_line, STACK));
    (void)rulekit_green(&g_line, 1, 4, EARLY);
    CHECK_EQ_U64(test, rulekit_leave(&g_line, 1), LANDLINE_APPLIED);
    waits(test, LANDRULE_NO_BUILD);
}

static void t_the_shortest_stack_gives_the_reason(ctest_t *test) {
    CHECK(test, rulekit_begin(&g_line, STACK));
    (void)rulekit_start(&g_line, 1, 4, EARLY);
    (void)rulekit_end(&g_line, 1, LANDLINE_DONE, 1);
    (void)rulekit_start(&g_line, 2, STACK, EARLY);
    waits(test, LANDRULE_RED_OPEN);
}

CTEST_SUITE("landrule_land", {"nothing_lands_without_a_build", t_nothing_lands_without_a_build},
            {"a_running_build_does_not_land", t_a_running_build_does_not_land},
            {"a_failed_or_void_build_does_not_land", t_a_failed_or_void_build_does_not_land},
            {"a_stack_lands_only_when_every_red_is_cleared", t_a_stack_lands_only_when_every_red_is_cleared},
            {"more_reds_than_named_ones_do_not_land", t_more_reds_than_named_ones_do_not_land},
            {"a_build_that_saw_three_checks_too_few_does_not_land", t_a_build_that_saw_three_checks_too_few_does_not_land},
            {"no_check_at_all_is_not_green", t_no_check_at_all_is_not_green},
            {"nothing_lands_while_a_landing_is_open", t_nothing_lands_while_a_landing_is_open},
            {"a_red_main_lets_only_a_repair_land", t_a_red_main_lets_only_a_repair_land},
            {"a_repair_that_was_green_before_main_went_red_is_built_again", t_a_repair_that_was_green_before_main_went_red_is_built_again},
            {"a_main_that_is_green_again_lets_all_land", t_a_main_that_is_green_again_lets_all_land},
            {"two_faults_two_repairs", t_two_faults_two_repairs},
            {"a_repair_that_mends_nothing_does_not_block_the_next", t_a_repair_that_mends_nothing_does_not_block_the_next},
            {"the_deepest_green_stack_lands_in_one_step", t_the_deepest_green_stack_lands_in_one_step},
            {"a_green_stack_whose_first_change_left_does_not_land", t_a_green_stack_whose_first_change_left_does_not_land},
            {"the_shortest_stack_gives_the_reason", t_the_shortest_stack_gives_the_reason})
