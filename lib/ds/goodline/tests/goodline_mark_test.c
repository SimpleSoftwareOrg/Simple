#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/goodline/goodline.h"
#include "lib/ds/goodline/src/goodline_internal.h"
#include "lib/ds/goodline/tests/goodline_kit.h"

enum { CHECK_ONE = GOODLINE_KIT_CHECK, CHECK_TWO = GOODLINE_KIT_OTHER };

static goodline g_line;

static void begin(uint32_t good, uint32_t red) {
    memset(&g_line, 0, sizeof g_line);
    goodline_kit_land_to(&g_line, good);
    (void)goodline_kit_green(&g_line, good);
    goodline_kit_land_to(&g_line, red);
    (void)goodline_kit_red(&g_line, red, CHECK_ONE);
}

static void check_span(ctest_t *test, uint32_t check, uint32_t older, uint32_t asked) {
    goodline_span span = goodline_span_of(&g_line, check);
    CHECK_EQ_U64(test, span.count, asked - older + 1u);
    for (uint32_t step = 0; step < span.count; step++) CHECK_EQ_U64(test, span.landings[step], older + step);
}

static void t_a_new_red_is_asked_between_green_and_red(ctest_t *test) {
    begin(4, 9);
    check_span(test, CHECK_ONE, 4, 9);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_TWO).count, 0);
    CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_ONE, 9), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).fault, 9);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 0);
}

static void t_a_red_old_tree_blames_nobody(ctest_t *test) {
    begin(4, 9);
    CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_ONE, goodline_span_of(&g_line, CHECK_ONE).landings[0]), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_MARKED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).fault, 0);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 0);
    begin(4, 9);
    CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_ONE, 0), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).fault, 0);
}

static void t_a_first_build_that_is_red_has_no_older_tree(ctest_t *test) {
    memset(&g_line, 0, sizeof g_line);
    goodline_kit_land_to(&g_line, 7);
    (void)goodline_kit_red(&g_line, 7, CHECK_ONE);
    check_span(test, CHECK_ONE, 7, 7);
    CHECK_EQ_U64(test, goodline_kit_since(&g_line, CHECK_ONE, 7, 7), GOODLINE_OUTSIDE_SPAN);
    CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_ONE, 7), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).fault, 0);
}

static void t_the_same_tree_can_prove_that_the_outside_is_well_again(ctest_t *test) {
    begin(4, 9);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 0);
    CHECK_EQ_U64(test, goodline_kit_gone(&g_line, CHECK_ONE, 8), GOODLINE_OLD_GREEN);
    CHECK_EQ_U64(test, goodline_kit_gone(&g_line, CHECK_ONE, 9), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 9);
}

static void t_good_moves_up_to_the_landing_before_the_guilty_one(ctest_t *test) {
    begin(4, 14);
    goodline_kit_land_to(&g_line, 20);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 20);
    CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_ONE, 9), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 8);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 8), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 8);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_MARKED);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 20);
}

static void t_nothing_more_is_built_when_good_stands_before_the_fault(ctest_t *test) {
    begin(4, 9);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 5);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 0);
}

static void t_the_first_of_two_faults_decides(ctest_t *test) {
    static const goodline_red reds[] = {{CHECK_ONE, false}, {CHECK_TWO, false}};
    begin(4, 9);
    goodline_kit_land_to(&g_line, 16);
    (void)goodline_kit_start(&g_line, 16);
    (void)goodline_kit_end(&g_line, 16, reds, 2);
    (void)goodline_kit_mark(&g_line, CHECK_TWO, 12);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 11);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 7);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 6);
}

static void t_a_second_red_check_is_asked_on_its_own_span(ctest_t *test) {
    static const goodline_red reds[] = {{CHECK_ONE, false}, {CHECK_TWO, false}};
    begin(4, 9);
    goodline_kit_land_to(&g_line, 16);
    (void)goodline_kit_start(&g_line, 16);
    CHECK_EQ_U64(test, goodline_kit_end(&g_line, 16, reds, 2), GOODLINE_APPLIED);
    check_span(test, CHECK_ONE, 4, 9);
    check_span(test, CHECK_TWO, 9, 16);
    CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_TWO, 12), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_ONE, 12), GOODLINE_OUTSIDE_SPAN);
}

static void t_a_whole_build_after_the_repair_ends_the_mark(ctest_t *test) {
    begin(4, 9);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 7);
    goodline_kit_land_to(&g_line, 12);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 6), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_MARKED);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 12), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_FREE);
    CHECK_EQ_U64(test, g_line.good, 12);
}

static void t_a_mark_that_is_gone_starts_the_next_span(ctest_t *test) {
    begin(4, 9);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 7);
    goodline_kit_land_to(&g_line, 20);
    CHECK_EQ_U64(test, goodline_kit_gone(&g_line, CHECK_ONE, 9), GOODLINE_OLD_GREEN);
    CHECK_EQ_U64(test, goodline_kit_gone(&g_line, CHECK_ONE, 13), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 4);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 11, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 0);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 20, CHECK_ONE), GOODLINE_APPLIED);
    check_span(test, CHECK_ONE, 13, 20);
}

static void t_a_later_red_needs_a_later_green(ctest_t *test) {
    begin(4, 9);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 7);
    goodline_kit_land_to(&g_line, 20);
    (void)goodline_kit_red(&g_line, 15, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).fault, 7);
    CHECK_EQ_U64(test, goodline_kit_gone(&g_line, CHECK_ONE, 15), GOODLINE_OLD_GREEN);
    CHECK_EQ_U64(test, goodline_kit_gone(&g_line, CHECK_ONE, 16), GOODLINE_APPLIED);
}

static void t_a_red_that_is_green_later_is_no_question(ctest_t *test) {
    begin(4, 14);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 9);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 8, CHECK_TWO), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_TWO).state, GOODLINE_GREEN_AGAIN);
    CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_TWO, 7), GOODLINE_NOT_ASKED);
    CHECK_EQ_U64(test, g_line.good, 4);
    CHECK_EQ_U64(test, goodline_kit_clear(&g_line, CHECK_TWO, 8), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 8);
}

static void t_a_question_ends_when_the_check_is_green_later(ctest_t *test) {
    begin(4, 9);
    goodline_kit_land_to(&g_line, 11);
    (void)goodline_kit_green(&g_line, 11);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_FREE);
    CHECK_EQ_U64(test, goodline_kit_clear(&g_line, CHECK_ONE, 9), GOODLINE_NOT_RED);
    CHECK_EQ_U64(test, g_line.good, 11);
}

static void begin_gone(uint32_t gone) {
    begin(4, 9);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 7);
    goodline_kit_land_to(&g_line, 20);
    (void)goodline_kit_gone(&g_line, CHECK_ONE, gone);
}

static void t_an_owed_red_keeps_the_tree_where_the_mark_went(ctest_t *test) {
    begin_gone(13);
    CHECK_EQ_U64(test, goodline_kit_owed(&g_line, 18, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 0);
    CHECK_EQ_U64(test, g_line.good, 4);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 20, CHECK_ONE), GOODLINE_APPLIED);
    check_span(test, CHECK_ONE, 13, 20);
}

static void t_an_owed_red_on_the_tree_where_the_mark_went_is_red(ctest_t *test) {
    begin_gone(13);
    CHECK_EQ_U64(test, goodline_kit_owed(&g_line, 13, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_FREE);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 20, CHECK_ONE), GOODLINE_APPLIED);
    check_span(test, CHECK_ONE, 4, 20);
}

static void t_an_owed_red_gets_no_question_from_a_withdrawn_one(ctest_t *test) {
    begin(4, 9);
    goodline_kit_land_to(&g_line, 16);
    (void)goodline_kit_owed(&g_line, 12, CHECK_ONE);
    (void)goodline_kit_withdraw(&g_line, 9);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 0);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 16, CHECK_ONE), GOODLINE_APPLIED);
    check_span(test, CHECK_ONE, 4, 16);
}

static void t_a_green_between_two_reds_ends_no_question(ctest_t *test) {
    begin(4, 9);
    goodline_kit_land_to(&g_line, 12);
    (void)goodline_kit_red(&g_line, 12, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 10), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_ASKED);
    CHECK_EQ_U64(test, g_line.good, 10);
}

static void t_a_red_tree_stays_red_when_its_question_ends(ctest_t *test) {
    begin(4, 9);
    goodline_kit_land_to(&g_line, 12);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 12, CHECK_TWO), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_FREE);
    CHECK_EQ_U64(test, g_line.good, 4);
}

static void t_a_tree_with_an_owed_red_is_no_first_step(ctest_t *test) {
    memset(&g_line, 0, sizeof g_line);
    goodline_kit_land_to(&g_line, 12);
    (void)goodline_kit_green(&g_line, 4);
    (void)goodline_kit_owed(&g_line, 9, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 12, CHECK_ONE), GOODLINE_APPLIED);
    check_span(test, CHECK_ONE, 4, 12);
}

static void t_a_red_that_is_told_twice_is_one_question(ctest_t *test) {
    static const goodline_red reds[] = {{CHECK_ONE, false}, {CHECK_ONE, false}};
    begin(4, 9);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 7);
    goodline_kit_land_to(&g_line, 13);
    (void)goodline_kit_gone(&g_line, CHECK_ONE, 13);
    (void)goodline_kit_start(&g_line, 13);
    CHECK_EQ_U64(test, goodline_kit_end(&g_line, 13, reds, 2), GOODLINE_APPLIED);
    check_span(test, CHECK_ONE, 13, 13);
}

static void t_a_green_after_the_red_is_no_older_tree(ctest_t *test) {
    begin(4, 9);
    goodline_kit_land_to(&g_line, 12);
    (void)goodline_kit_red(&g_line, 12, CHECK_ONE);
    (void)goodline_kit_clear(&g_line, CHECK_ONE, 12);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 7);
    (void)goodline_kit_gone(&g_line, CHECK_ONE, 10);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 11, CHECK_ONE), GOODLINE_APPLIED);
    check_span(test, CHECK_ONE, 10, 11);
}

static void t_an_owed_red_under_a_question_moves_nothing_to_itself(ctest_t *test) {
    begin(4, 9);
    (void)goodline_kit_withdraw(&g_line, 4);
    (void)goodline_kit_owed(&g_line, 4, CHECK_ONE);
    check_span(test, CHECK_ONE, 1, 9);
}

static void t_a_question_without_a_landing_is_forgotten(ctest_t *test) {
    const goodline_landing *row;
    memset(&g_line, 0, sizeof g_line);
    g_line.marks[0].check = CHECK_ONE;
    goodline_ask(&g_line, 0, 1);
    CHECK_EQ_U64(test, g_line.marks[0].state, GOODLINE_FREE);
    CHECK_EQ_U64(test, g_line.marks[0].check, 0);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 0);
    memset(&g_line, 0, sizeof g_line);
    goodline_kit_land_to(&g_line, 300);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 300, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.marks[0].state, GOODLINE_ASKED);
    CHECK_EQ_U64(test, g_line.marks[0].check, CHECK_ONE);
    CHECK(test, goodline_find(&g_line, 10) == 0);
    goodline_ask(&g_line, 0, 10);
    CHECK_EQ_U64(test, g_line.marks[0].state, GOODLINE_FREE);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 0);
    row = goodline_find(&g_line, 300);
    CHECK(test, row != 0 && row->red_marks == 0 && row->held != 0);
}

CTEST_SUITE("goodline_mark",
            {"a_new_red_is_asked_between_green_and_red", t_a_new_red_is_asked_between_green_and_red},
            {"a_question_without_a_landing_is_forgotten", t_a_question_without_a_landing_is_forgotten},
            {"a_red_old_tree_blames_nobody", t_a_red_old_tree_blames_nobody},
            {"a_first_build_that_is_red_has_no_older_tree", t_a_first_build_that_is_red_has_no_older_tree},
            {"the_same_tree_can_prove_that_the_outside_is_well_again", t_the_same_tree_can_prove_that_the_outside_is_well_again},
            {"good_moves_up_to_the_landing_before_the_guilty_one", t_good_moves_up_to_the_landing_before_the_guilty_one},
            {"nothing_more_is_built_when_good_stands_before_the_fault", t_nothing_more_is_built_when_good_stands_before_the_fault},
            {"the_first_of_two_faults_decides", t_the_first_of_two_faults_decides},
            {"a_second_red_check_is_asked_on_its_own_span", t_a_second_red_check_is_asked_on_its_own_span},
            {"a_whole_build_after_the_repair_ends_the_mark", t_a_whole_build_after_the_repair_ends_the_mark},
            {"a_mark_that_is_gone_starts_the_next_span", t_a_mark_that_is_gone_starts_the_next_span},
            {"a_later_red_needs_a_later_green", t_a_later_red_needs_a_later_green},
            {"a_red_that_is_green_later_is_no_question", t_a_red_that_is_green_later_is_no_question},
            {"a_question_ends_when_the_check_is_green_later", t_a_question_ends_when_the_check_is_green_later},
            {"an_owed_red_keeps_the_tree_where_the_mark_went", t_an_owed_red_keeps_the_tree_where_the_mark_went},
            {"an_owed_red_on_the_tree_where_the_mark_went_is_red", t_an_owed_red_on_the_tree_where_the_mark_went_is_red},
            {"an_owed_red_gets_no_question_from_a_withdrawn_one", t_an_owed_red_gets_no_question_from_a_withdrawn_one},
            {"a_green_between_two_reds_ends_no_question", t_a_green_between_two_reds_ends_no_question},
            {"a_red_tree_stays_red_when_its_question_ends", t_a_red_tree_stays_red_when_its_question_ends},
            {"a_tree_with_an_owed_red_is_no_first_step", t_a_tree_with_an_owed_red_is_no_first_step},
            {"a_red_that_is_told_twice_is_one_question", t_a_red_that_is_told_twice_is_one_question},
            {"a_green_after_the_red_is_no_older_tree", t_a_green_after_the_red_is_no_older_tree},
            {"an_owed_red_under_a_question_moves_nothing_to_itself", t_an_owed_red_under_a_question_moves_nothing_to_itself})
