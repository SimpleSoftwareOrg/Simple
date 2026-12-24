#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/landline/landline.h"
#include "lib/ds/landrule/landrule.h"
#include "lib/ds/landrule/tests/landrule_kit.h"

enum { NOW = 5000, FULL = 20, MANY_REDS = LANDLINE_NAMED_REDS + 1, HOUR = 3600 };

static landline g_line;

static void starts(ctest_t *test, uint32_t depth) {
    landrule_build next = landrule_next_build(&g_line, NOW);
    CHECK_EQ_U64(test, next.step, LANDRULE_START);
    CHECK_EQ_U64(test, next.depth, depth);
    CHECK_EQ_U64(test, next.digest, landline_digest(&g_line, depth));
    CHECK_EQ_U64(test, next.number, 0);
}

static void nothing(ctest_t *test) {
    landrule_build next = landrule_next_build(&g_line, NOW);
    CHECK_EQ_U64(test, next.step, LANDRULE_NOTHING);
    CHECK_EQ_U64(test, next.depth, 0);
}

static void starts_as(ctest_t *test, uint32_t build, uint32_t depth) {
    starts(test, depth);
    CHECK_EQ_U64(test, rulekit_start(&g_line, build, depth, NOW), LANDLINE_APPLIED);
}

static void clear_named(ctest_t *test, uint32_t build, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) CHECK_EQ_U64(test, rulekit_clear(&g_line, build, KIT_CHECK + index), LANDLINE_APPLIED);
}

static void t_the_first_four_eight_and_twelve_are_built_the_shortest_first(ctest_t *test) {
    rulekit_begin(&g_line, FULL);
    starts_as(test, 1, 4);
    starts_as(test, 2, 8);
    starts_as(test, 3, 12);
    nothing(test);
    for (uint32_t build = 1; build <= 3; build++) rulekit_end(&g_line, build, LANDLINE_DONE, 1);
    nothing(test);
}

static void t_a_short_line_is_built_as_far_as_it_waits(ctest_t *test) {
    rulekit_begin(&g_line, 0);
    nothing(test);
    rulekit_begin(&g_line, 3);
    starts_as(test, 1, 3);
    nothing(test);
    rulekit_begin(&g_line, 4);
    starts_as(test, 1, 4);
    nothing(test);
    rulekit_begin(&g_line, 5);
    starts_as(test, 1, 4);
    starts_as(test, 2, 5);
    nothing(test);
}

static void t_a_green_tree_is_not_started_again(ctest_t *test) {
    rulekit_begin(&g_line, 2);
    CHECK_EQ_U64(test, rulekit_green(&g_line, 1, 2, NOW), LANDLINE_APPLIED);
    nothing(test);
}

static void t_an_open_red_is_not_started_again_nor_when_it_is_cleared(ctest_t *test) {
    rulekit_begin(&g_line, 2);
    rulekit_start(&g_line, 1, 2, NOW);
    rulekit_end(&g_line, 1, LANDLINE_DONE, LANDLINE_NAMED_REDS);
    clear_named(test, 1, LANDLINE_NAMED_REDS - 1);
    nothing(test);
    CHECK_EQ_U64(test, rulekit_clear(&g_line, 1, KIT_CHECK + LANDLINE_NAMED_REDS - 1), LANDLINE_APPLIED);
    nothing(test);
    CHECK_EQ_U64(test, landrule_may_land(&g_line).depth, 2);
}

static void t_a_failed_or_void_build_is_started_again(ctest_t *test) {
    rulekit_begin(&g_line, 6);
    rulekit_start(&g_line, 1, 4, NOW);
    rulekit_start(&g_line, 2, 6, NOW);
    rulekit_end(&g_line, 1, LANDLINE_MACHINE_FAILED, 0);
    starts_as(test, 3, 4);
    rulekit_end(&g_line, 2, LANDLINE_VOID, 0);
    starts_as(test, 4, 6);
    nothing(test);
}

static void t_seventeen_reds_are_built_again_after_sixteen_are_cleared(ctest_t *test) {
    rulekit_begin(&g_line, 2);
    rulekit_start(&g_line, 1, 2, NOW);
    rulekit_end(&g_line, 1, LANDLINE_DONE, MANY_REDS);
    clear_named(test, 1, LANDLINE_NAMED_REDS - 1);
    nothing(test);
    rulekit_clear(&g_line, 1, KIT_CHECK + LANDLINE_NAMED_REDS - 1);
    starts_as(test, 2, 2);
    nothing(test);
}

static void t_a_build_that_saw_other_checks_than_required_is_built_again(ctest_t *test) {
    rulekit_begin(&g_line, 2);
    rulekit_start(&g_line, 1, 2, NOW);
    rulekit_end_seen(&g_line, 1, KIT_REQUIRED, KIT_REQUIRED - 3);
    starts(test, 2);
}

static void t_a_build_is_void_at_exactly_sixty_minutes(ctest_t *test) {
    landrule_build next;
    rulekit_begin(&g_line, 2);
    rulekit_start(&g_line, 7, 2, NOW);
    CHECK_EQ_U64(test, landrule_next_build(&g_line, NOW + HOUR - 1).step, LANDRULE_NOTHING);
    next = landrule_next_build(&g_line, NOW + HOUR);
    CHECK_EQ_U64(test, next.step, LANDRULE_VOID);
    CHECK_EQ_U64(test, next.number, 7);
    CHECK_EQ_U64(test, landrule_next_build(&g_line, NOW - 1).step, LANDRULE_NOTHING);
    CHECK_EQ_U64(test, rulekit_end(&g_line, 7, LANDLINE_VOID, 0), LANDLINE_APPLIED);
    next = landrule_next_build(&g_line, NOW + HOUR);
    CHECK_EQ_U64(test, next.step, LANDRULE_START);
    CHECK_EQ_U64(test, next.depth, 2);
}

static void t_a_build_that_is_not_current_becomes_void_too_but_no_ended_one(ctest_t *test) {
    rulekit_begin(&g_line, 2);
    rulekit_green(&g_line, 1, 1, NOW);
    rulekit_start(&g_line, 2, 2, NOW);
    rulekit_leave(&g_line, 2);
    CHECK_EQ_U64(test, landrule_next_build(&g_line, NOW + HOUR).step, LANDRULE_VOID);
    CHECK_EQ_U64(test, landrule_next_build(&g_line, NOW + HOUR).number, 2);
    rulekit_end(&g_line, 2, LANDLINE_VOID, 0);
    CHECK_EQ_U64(test, landrule_next_build(&g_line, NOW + HOUR).step, LANDRULE_NOTHING);
}

static void t_three_running_builds_that_are_not_current_do_not_stop_a_new_one(ctest_t *test) {
    rulekit_begin(&g_line, FULL);
    for (uint32_t build = 1; build <= 3; build++) rulekit_start(&g_line, build, build * 4, NOW);
    nothing(test);
    CHECK_EQ_U64(test, rulekit_leave(&g_line, 1), LANDLINE_APPLIED);
    starts(test, 4);
}

static void t_three_current_builds_stop_a_new_one_at_any_depth(ctest_t *test) {
    rulekit_begin(&g_line, FULL);
    for (uint32_t build = 1; build <= 3; build++) rulekit_start(&g_line, build, build, NOW);
    nothing(test);
    rulekit_end(&g_line, 2, LANDLINE_DONE, 0);
    starts(test, 4);
}

static void t_a_red_main_builds_all_repairs_and_nothing_else(ctest_t *test) {
    rulekit_begin(&g_line, 5);
    rulekit_main_red(&g_line, KIT_CHECK, NOW - 1);
    nothing(test);
    for (uint32_t seat = 6; seat <= 10; seat++) rulekit_join_repair(&g_line, seat);
    starts_as(test, 1, 5);
    nothing(test);
    for (uint32_t seat = 11; seat <= 22; seat++) rulekit_join_repair(&g_line, seat);
    starts_as(test, 2, LANDRULE_REPAIRS);
    nothing(test);
    rulekit_main_green(&g_line, KIT_CHECK);
    starts(test, 4);
}

static void t_a_held_change_is_not_built(ctest_t *test) {
    rulekit_begin(&g_line, 3);
    CHECK_EQ_U64(test, rulekit_hold(&g_line, 2, 1), LANDLINE_APPLIED);
    starts(test, 2);
}

static void t_no_build_before_main_is_known(ctest_t *test) {
    memset(&g_line, 0, sizeof g_line);
    CHECK_EQ_U64(test, rulekit_join(&g_line, 1), LANDLINE_APPLIED);
    nothing(test);
    rulekit_main_moved(&g_line, 1);
    starts(test, 1);
}

static void t_a_start_comes_again_while_all_sixteen_builds_are_current(ctest_t *test) {
    rulekit_begin_full(&g_line, NOW);
    starts(test, 4);
    CHECK_EQ_U64(test, rulekit_start(&g_line, LANDLINE_BUILDS + 1, 4, NOW), LANDLINE_BUILDS_FULL);
    starts(test, 4);
    CHECK_EQ_U64(test, rulekit_main_moved(&g_line, 2), LANDLINE_APPLIED);
    starts_as(test, LANDLINE_BUILDS + 1, 4);
}

static void t_the_sixteenth_repair_after_a_landing_waits_until_one_leaves(ctest_t *test) {
    rulekit_begin(&g_line, 1);
    rulekit_green(&g_line, 1, 1, NOW);
    CHECK_EQ_U64(test, rulekit_land(&g_line, 1), LANDLINE_APPLIED);
    rulekit_main_red(&g_line, KIT_CHECK, NOW - 1);
    for (uint32_t repair = 1; repair < LANDRULE_REPAIRS; repair++) {
        rulekit_join_repair(&g_line, repair + 1);
        starts_as(test, repair + 1, repair);
        rulekit_end(&g_line, repair + 1, LANDLINE_DONE, 1);
    }
    rulekit_join_repair(&g_line, LANDRULE_REPAIRS + 1);
    starts(test, LANDRULE_REPAIRS);
    CHECK_EQ_U64(test, rulekit_start(&g_line, LANDRULE_REPAIRS + 1, LANDRULE_REPAIRS, NOW), LANDLINE_BUILDS_FULL);
    CHECK_EQ_U64(test, rulekit_leave(&g_line, LANDRULE_REPAIRS), LANDLINE_APPLIED);
    starts_as(test, LANDRULE_REPAIRS + 1, LANDRULE_REPAIRS - 1);
}

CTEST_SUITE("landrule_build",
            {"the_first_four_eight_and_twelve_are_built_the_shortest_first", t_the_first_four_eight_and_twelve_are_built_the_shortest_first},
            {"a_short_line_is_built_as_far_as_it_waits", t_a_short_line_is_built_as_far_as_it_waits},
            {"a_green_tree_is_not_started_again", t_a_green_tree_is_not_started_again},
            {"an_open_red_is_not_started_again_nor_when_it_is_cleared", t_an_open_red_is_not_started_again_nor_when_it_is_cleared},
            {"a_failed_or_void_build_is_started_again", t_a_failed_or_void_build_is_started_again},
            {"seventeen_reds_are_built_again_after_sixteen_are_cleared", t_seventeen_reds_are_built_again_after_sixteen_are_cleared},
            {"a_build_that_saw_other_checks_than_required_is_built_again", t_a_build_that_saw_other_checks_than_required_is_built_again},
            {"a_build_is_void_at_exactly_sixty_minutes", t_a_build_is_void_at_exactly_sixty_minutes},
            {"a_build_that_is_not_current_becomes_void_too_but_no_ended_one", t_a_build_that_is_not_current_becomes_void_too_but_no_ended_one},
            {"three_running_builds_that_are_not_current_do_not_stop_a_new_one",
             t_three_running_builds_that_are_not_current_do_not_stop_a_new_one},
            {"three_current_builds_stop_a_new_one_at_any_depth", t_three_current_builds_stop_a_new_one_at_any_depth},
            {"a_red_main_builds_all_repairs_and_nothing_else", t_a_red_main_builds_all_repairs_and_nothing_else},
            {"a_held_change_is_not_built", t_a_held_change_is_not_built},
            {"no_build_before_main_is_known", t_no_build_before_main_is_known},
            {"a_start_comes_again_while_all_sixteen_builds_are_current", t_a_start_comes_again_while_all_sixteen_builds_are_current},
            {"the_sixteenth_repair_after_a_landing_waits_until_one_leaves",
             t_the_sixteenth_repair_after_a_landing_waits_until_one_leaves})
