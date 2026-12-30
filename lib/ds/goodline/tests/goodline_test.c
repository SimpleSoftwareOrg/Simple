#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/goodline/goodline.h"
#include "lib/ds/goodline/tests/goodline_kit.h"

enum { CHECK_ONE = GOODLINE_KIT_CHECK, CHECK_TWO = GOODLINE_KIT_OTHER };

static goodline g_line;

static void begin(uint32_t landings) {
    memset(&g_line, 0, sizeof g_line);
    goodline_kit_land_to(&g_line, landings);
}

static void t_good_moves_only_to_the_tree_that_was_green(ctest_t *test) {
    begin(10);
    CHECK_EQ_U64(test, g_line.good, 0);
    CHECK_EQ_U64(test, goodline_kit_start(&g_line, 10), GOODLINE_APPLIED);
    goodline_kit_land_to(&g_line, 14);
    CHECK_EQ_U64(test, goodline_kit_end(&g_line, 10, 0, 0), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 10);
    CHECK_EQ_MEM(test, g_line.good_tree, GOODLINE_TREE_BYTES, goodline_find(&g_line, 10)->tree, GOODLINE_TREE_BYTES);
    CHECK_EQ_U64(test, g_line.good_tree[0], 10);
}

static void t_good_never_goes_back(ctest_t *test) {
    begin(14);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 14), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 9), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 14);
    CHECK_EQ_U64(test, g_line.good_tree[0], 14);
}

static void t_a_red_holds_good(ctest_t *test) {
    begin(1);
    (void)goodline_kit_green(&g_line, 1);
    goodline_kit_land_to(&g_line, 5);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 5, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 1);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 0);
}

static void t_an_old_unsteady_red_does_not_stop_good(ctest_t *test) {
    begin(1);
    (void)goodline_kit_green(&g_line, 1);
    goodline_kit_land_to(&g_line, 5);
    (void)goodline_kit_red(&g_line, 5, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_clear(&g_line, CHECK_ONE, 5), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 5);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_FREE);
}

static void t_every_red_of_the_tree_has_to_be_cleared(ctest_t *test) {
    static const goodline_red reds[] = {{CHECK_ONE, false}, {CHECK_TWO, false}};
    begin(1);
    (void)goodline_kit_green(&g_line, 1);
    goodline_kit_land_to(&g_line, 5);
    (void)goodline_kit_start(&g_line, 5);
    (void)goodline_kit_end(&g_line, 5, reds, 2);
    CHECK_EQ_U64(test, goodline_kit_clear(&g_line, CHECK_TWO, 5), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 1);
    CHECK_EQ_U64(test, goodline_kit_clear(&g_line, CHECK_ONE, 5), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 5);
}

static void t_a_red_is_cleared_on_its_own_tree_only(ctest_t *test) {
    begin(1);
    (void)goodline_kit_green(&g_line, 1);
    goodline_kit_land_to(&g_line, 5);
    (void)goodline_kit_red(&g_line, 5, CHECK_ONE);
    goodline_kit_land_to(&g_line, 9);
    (void)goodline_kit_red(&g_line, 9, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_clear(&g_line, CHECK_ONE, 5), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 5);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_ASKED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).older, 5);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).asked, 9);
    CHECK_EQ_U64(test, goodline_kit_clear(&g_line, CHECK_ONE, 9), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 9);
}

static void t_an_older_red_can_still_be_cleared(ctest_t *test) {
    begin(1);
    (void)goodline_kit_green(&g_line, 1);
    goodline_kit_land_to(&g_line, 12);
    (void)goodline_kit_start(&g_line, 12);
    (void)goodline_kit_end(&g_line, 12, (const goodline_red[]){{CHECK_ONE, false}, {CHECK_TWO, false}}, 2);
    (void)goodline_kit_mark(&g_line, CHECK_TWO, 8);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 7, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_clear(&g_line, CHECK_ONE, 12), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_GREEN_AGAIN);
    CHECK_EQ_U64(test, g_line.good, 1);
    CHECK_EQ_U64(test, goodline_kit_clear(&g_line, CHECK_ONE, 7), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 7);
}

static void t_an_owed_red_does(ctest_t *test) {
    begin(1);
    (void)goodline_kit_green(&g_line, 1);
    goodline_kit_land_to(&g_line, 5);
    CHECK_EQ_U64(test, goodline_kit_owed(&g_line, 5, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 1);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_FREE);
    CHECK_EQ_U64(test, goodline_kit_clear(&g_line, CHECK_ONE, 5), GOODLINE_NOT_RED);
    goodline_kit_land_to(&g_line, 6);
    (void)goodline_kit_green(&g_line, 6);
    CHECK_EQ_U64(test, g_line.good, 6);
}

static void t_a_red_that_became_owed_is_not_cleared_away(ctest_t *test) {
    begin(1);
    (void)goodline_kit_green(&g_line, 1);
    goodline_kit_land_to(&g_line, 5);
    (void)goodline_kit_red(&g_line, 5, CHECK_ONE);
    goodline_kit_land_to(&g_line, 6);
    (void)goodline_kit_owed(&g_line, 6, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_clear(&g_line, CHECK_ONE, 6), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 1);
}

static void t_unsteady_since_a_landing_marks_it(ctest_t *test) {
    begin(1);
    (void)goodline_kit_green(&g_line, 1);
    goodline_kit_land_to(&g_line, 9);
    (void)goodline_kit_red(&g_line, 9, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_since(&g_line, CHECK_ONE, 9, 6), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_MARKED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).fault, 6);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).unsteady, 1);
    CHECK_EQ_U64(test, g_line.good, 1);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 5);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 5), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 5);
}

static void t_a_lucky_green_does_not_end_an_unsteady_mark(ctest_t *test) {
    begin(1);
    (void)goodline_kit_green(&g_line, 1);
    goodline_kit_land_to(&g_line, 9);
    (void)goodline_kit_red(&g_line, 9, CHECK_ONE);
    (void)goodline_kit_since(&g_line, CHECK_ONE, 9, 6);
    goodline_kit_land_to(&g_line, 12);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 6), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 12), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 1);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_MARKED);
    CHECK_EQ_U64(test, goodline_kit_gone(&g_line, CHECK_ONE, 11), GOODLINE_OLD_GREEN);
    CHECK_EQ_U64(test, goodline_kit_gone(&g_line, CHECK_ONE, 12), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 12);
}

static void t_an_unsteady_mark_holds_what_was_built_before_it(ctest_t *test) {
    static const goodline_red reds[] = {{CHECK_ONE, false}, {CHECK_TWO, false}};
    begin(1);
    (void)goodline_kit_green(&g_line, 1);
    goodline_kit_land_to(&g_line, 9);
    (void)goodline_kit_start(&g_line, 9);
    (void)goodline_kit_end(&g_line, 9, reds, 2);
    (void)goodline_kit_red(&g_line, 7, CHECK_TWO);
    CHECK_EQ_U64(test, goodline_kit_since(&g_line, CHECK_ONE, 9, 6), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_clear(&g_line, CHECK_TWO, 7), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 1);
}

static void t_an_unsteady_mark_can_go_before_the_next_build(ctest_t *test) {
    begin(1);
    (void)goodline_kit_green(&g_line, 1);
    goodline_kit_land_to(&g_line, 12);
    (void)goodline_kit_red(&g_line, 9, CHECK_ONE);
    (void)goodline_kit_since(&g_line, CHECK_ONE, 9, 6);
    CHECK_EQ_U64(test, goodline_kit_gone(&g_line, CHECK_ONE, 10), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 12), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 12);
}

static void t_a_later_red_that_is_cleared_leaves_the_question(ctest_t *test) {
    begin(1);
    (void)goodline_kit_green(&g_line, 1);
    goodline_kit_land_to(&g_line, 5);
    (void)goodline_kit_red(&g_line, 5, CHECK_ONE);
    goodline_kit_land_to(&g_line, 9);
    (void)goodline_kit_red(&g_line, 9, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_clear(&g_line, CHECK_ONE, 9), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 9);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_ASKED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).asked, 5);
}

static void t_an_unsteady_mark_leaves_the_landings_before_it(ctest_t *test) {
    static const goodline_red reds[] = {{CHECK_ONE, false}, {CHECK_TWO, false}};
    begin(1);
    (void)goodline_kit_green(&g_line, 1);
    goodline_kit_land_to(&g_line, 9);
    (void)goodline_kit_start(&g_line, 9);
    (void)goodline_kit_end(&g_line, 9, reds, 2);
    (void)goodline_kit_red(&g_line, 5, CHECK_TWO);
    (void)goodline_kit_since(&g_line, CHECK_ONE, 9, 6);
    CHECK_EQ_U64(test, goodline_kit_clear(&g_line, CHECK_TWO, 5), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 5);
}

static void t_a_cleared_red_is_green_next_to_an_owed_one(ctest_t *test) {
    static const goodline_red reds[] = {{CHECK_ONE, false}, {CHECK_TWO, true}};
    begin(1);
    (void)goodline_kit_green(&g_line, 1);
    goodline_kit_land_to(&g_line, 12);
    (void)goodline_kit_start(&g_line, 12);
    (void)goodline_kit_end(&g_line, 12, reds, 2);
    (void)goodline_kit_red(&g_line, 7, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_clear(&g_line, CHECK_ONE, 12), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_GREEN_AGAIN);
    CHECK_EQ_U64(test, g_line.good, 1);
}

CTEST_SUITE("goodline",
            {"good_moves_only_to_the_tree_that_was_green", t_good_moves_only_to_the_tree_that_was_green},
            {"good_never_goes_back", t_good_never_goes_back},
            {"a_red_holds_good", t_a_red_holds_good},
            {"an_old_unsteady_red_does_not_stop_good", t_an_old_unsteady_red_does_not_stop_good},
            {"every_red_of_the_tree_has_to_be_cleared", t_every_red_of_the_tree_has_to_be_cleared},
            {"a_red_is_cleared_on_its_own_tree_only", t_a_red_is_cleared_on_its_own_tree_only},
            {"an_older_red_can_still_be_cleared", t_an_older_red_can_still_be_cleared},
            {"an_owed_red_does", t_an_owed_red_does},
            {"a_red_that_became_owed_is_not_cleared_away", t_a_red_that_became_owed_is_not_cleared_away},
            {"unsteady_since_a_landing_marks_it", t_unsteady_since_a_landing_marks_it},
            {"a_lucky_green_does_not_end_an_unsteady_mark", t_a_lucky_green_does_not_end_an_unsteady_mark},
            {"an_unsteady_mark_holds_what_was_built_before_it", t_an_unsteady_mark_holds_what_was_built_before_it},
            {"an_unsteady_mark_can_go_before_the_next_build", t_an_unsteady_mark_can_go_before_the_next_build},
            {"a_later_red_that_is_cleared_leaves_the_question", t_a_later_red_that_is_cleared_leaves_the_question},
            {"an_unsteady_mark_leaves_the_landings_before_it", t_an_unsteady_mark_leaves_the_landings_before_it},
            {"a_cleared_red_is_green_next_to_an_owed_one", t_a_cleared_red_is_green_next_to_an_owed_one})
