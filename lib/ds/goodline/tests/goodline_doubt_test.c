#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/goodline/goodline.h"
#include "lib/ds/goodline/tests/goodline_kit.h"

enum { CHECK_ONE = GOODLINE_KIT_CHECK, GOOD = 4, LATER = 9 };

static goodline g_line;

static const goodline_limits limits = {64, 14400};

static void begin(void) {
    memset(&g_line, 0, sizeof g_line);
    goodline_kit_land_to(&g_line, GOOD);
    (void)goodline_kit_green(&g_line, GOOD);
    goodline_kit_land_to(&g_line, LATER);
}

static void check_span(ctest_t *test, uint32_t older, uint32_t asked) {
    goodline_span span = goodline_span_of(&g_line, CHECK_ONE);
    CHECK_EQ_U64(test, span.count, asked - older + 1u);
    CHECK_EQ_U64(test, span.landings[0], older);
}

static bool is_doubted(void) {
    return goodline_look(&g_line, &limits, GOODLINE_KIT_TIME).doubted;
}

static void t_a_withdrawn_answer_marks_good_and_holds_it(ctest_t *test) {
    begin();
    (void)goodline_kit_red(&g_line, LATER, CHECK_ONE);
    CHECK(test, !is_doubted());
    CHECK_EQ_U64(test, goodline_kit_withdraw(&g_line, GOOD), GOODLINE_APPLIED);
    CHECK(test, is_doubted());
    CHECK_EQ_U64(test, g_line.good, GOOD);
    CHECK_EQ_U64(test, goodline_kit_clear(&g_line, CHECK_ONE, LATER), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, GOOD);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), GOOD);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, GOOD), GOODLINE_APPLIED);
    CHECK(test, !is_doubted());
    CHECK_EQ_U64(test, g_line.good, LATER);
}

static void t_a_build_that_began_before_the_doubt_is_not_fresh(ctest_t *test) {
    begin();
    (void)goodline_kit_start(&g_line, LATER);
    CHECK_EQ_U64(test, goodline_kit_withdraw(&g_line, GOOD), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_end(&g_line, LATER, 0, 0), GOODLINE_APPLIED);
    CHECK(test, is_doubted());
    CHECK_EQ_U64(test, g_line.good, GOOD);
}

static void t_a_fresh_green_of_a_later_landing_moves_good(ctest_t *test) {
    begin();
    (void)goodline_kit_withdraw(&g_line, GOOD);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, GOOD, CHECK_ONE), GOODLINE_APPLIED);
    CHECK(test, is_doubted());
    CHECK_EQ_U64(test, goodline_next_build(&g_line), LATER);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, LATER), GOODLINE_APPLIED);
    CHECK(test, !is_doubted());
    CHECK_EQ_U64(test, g_line.good, LATER);
}

static void t_a_green_of_an_older_landing_ends_no_doubt(ctest_t *test) {
    begin();
    (void)goodline_kit_withdraw(&g_line, GOOD);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, GOOD - 1), GOODLINE_APPLIED);
    CHECK(test, is_doubted());
}

static void t_a_lost_build_is_asked_again(ctest_t *test) {
    begin();
    (void)goodline_kit_withdraw(&g_line, GOOD);
    (void)goodline_kit_start(&g_line, GOOD);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 0);
    CHECK_EQ_U64(test, goodline_kit_lost(&g_line, GOOD), GOODLINE_APPLIED);
    CHECK(test, is_doubted());
    CHECK_EQ_U64(test, goodline_next_build(&g_line), GOOD);
}

static void t_a_later_answer_that_is_withdrawn_moves_nothing(ctest_t *test) {
    begin();
    (void)goodline_kit_start(&g_line, LATER);
    (void)goodline_kit_withdraw(&g_line, GOOD);
    (void)goodline_kit_end(&g_line, LATER, 0, 0);
    CHECK_EQ_U64(test, goodline_kit_withdraw(&g_line, LATER), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, GOOD), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, GOOD);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), LATER);
}

static void t_a_withdrawn_red_can_be_green(ctest_t *test) {
    begin();
    (void)goodline_kit_owed(&g_line, LATER, CHECK_ONE + 1);
    (void)goodline_kit_withdraw(&g_line, LATER);
    CHECK(test, !is_doubted());
    (void)goodline_kit_red(&g_line, LATER, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_withdraw(&g_line, LATER), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_clear(&g_line, CHECK_ONE, LATER), GOODLINE_NOT_RED);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, LATER), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_FREE);
    CHECK_EQ_U64(test, g_line.good, LATER);
}

static void t_a_green_before_a_withdrawn_build_keeps_a_short_span(ctest_t *test) {
    begin();
    (void)goodline_kit_red(&g_line, LATER, CHECK_ONE);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, LATER);
    goodline_kit_land_to(&g_line, 40);
    (void)goodline_kit_red(&g_line, 24, CHECK_ONE);
    (void)goodline_kit_withdraw(&g_line, 24);
    CHECK_EQ_U64(test, goodline_kit_gone(&g_line, CHECK_ONE, LATER + 1), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 40, CHECK_ONE), GOODLINE_APPLIED);
    check_span(test, 24, 40);
}

static void t_nothing_before_good_is_built_for_a_fault_under_it(ctest_t *test) {
    begin();
    (void)goodline_kit_green(&g_line, LATER);
    (void)goodline_kit_withdraw(&g_line, LATER);
    (void)goodline_kit_red(&g_line, LATER, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_ONE, LATER - 2), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, LATER);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 0);
}

static void t_the_newest_green_wins_across_the_end_of_the_memory(ctest_t *test) {
    memset(&g_line, 0, sizeof g_line);
    goodline_kit_land_to(&g_line, 250);
    (void)goodline_kit_green(&g_line, 250);
    goodline_kit_land_to(&g_line, 258);
    (void)goodline_kit_red(&g_line, 254, CHECK_ONE);
    (void)goodline_kit_red(&g_line, 258, CHECK_ONE);
    (void)goodline_kit_withdraw(&g_line, 250);
    (void)goodline_kit_clear(&g_line, CHECK_ONE, 254);
    (void)goodline_kit_clear(&g_line, CHECK_ONE, 258);
    CHECK_EQ_U64(test, g_line.good, 250);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 250), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 258);
}

static void t_a_question_ends_with_its_withdrawn_red(ctest_t *test) {
    begin();
    (void)goodline_kit_red(&g_line, LATER, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_withdraw(&g_line, LATER), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_FREE);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), LATER);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, LATER, CHECK_ONE), GOODLINE_APPLIED);
    check_span(test, GOOD, LATER);
}

static void t_a_question_moves_from_a_withdrawn_red_to_the_next(ctest_t *test) {
    begin();
    (void)goodline_kit_red(&g_line, LATER, CHECK_ONE);
    goodline_kit_land_to(&g_line, 16);
    (void)goodline_kit_red(&g_line, 12, CHECK_ONE);
    (void)goodline_kit_red(&g_line, 16, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_withdraw(&g_line, 12), GOODLINE_APPLIED);
    check_span(test, GOOD, LATER);
    CHECK_EQ_U64(test, goodline_kit_withdraw(&g_line, LATER), GOODLINE_APPLIED);
    check_span(test, GOOD, 16);
}

static void t_a_question_moves_from_a_withdrawn_red_to_an_older_one(ctest_t *test) {
    begin();
    (void)goodline_kit_red(&g_line, LATER, CHECK_ONE);
    (void)goodline_kit_red(&g_line, 7, CHECK_ONE);
    check_span(test, GOOD, LATER);
    (void)goodline_kit_withdraw(&g_line, LATER);
    check_span(test, GOOD, 7);
}

static void t_a_green_after_the_last_red_leaves_no_question(ctest_t *test) {
    begin();
    (void)goodline_kit_red(&g_line, LATER, CHECK_ONE);
    (void)goodline_kit_red(&g_line, 6, CHECK_ONE);
    (void)goodline_kit_green(&g_line, 7);
    (void)goodline_kit_withdraw(&g_line, LATER);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_GREEN_AGAIN);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, LATER, CHECK_ONE), GOODLINE_APPLIED);
    check_span(test, 7, LATER);
}

static void t_a_mark_stays_when_its_red_is_withdrawn(ctest_t *test) {
    begin();
    (void)goodline_kit_red(&g_line, LATER, CHECK_ONE);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 7);
    (void)goodline_kit_withdraw(&g_line, LATER);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 6), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_MARKED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).fault, 7);
}

static void t_a_question_loses_its_withdrawn_older_tree(ctest_t *test) {
    begin();
    (void)goodline_kit_green(&g_line, 6);
    (void)goodline_kit_red(&g_line, LATER, CHECK_ONE);
    check_span(test, 6, LATER);
    (void)goodline_kit_withdraw(&g_line, 6);
    check_span(test, GOOD, LATER);
    (void)goodline_kit_withdraw(&g_line, GOOD);
    check_span(test, 1, LATER);
}

static void t_a_green_that_ended_a_mark_counts_after_a_withdrawal(ctest_t *test) {
    begin();
    (void)goodline_kit_red(&g_line, LATER, CHECK_ONE);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 7);
    goodline_kit_land_to(&g_line, 24);
    (void)goodline_kit_gone(&g_line, CHECK_ONE, 13);
    (void)goodline_kit_green(&g_line, 11);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_GREEN_AGAIN);
    (void)goodline_kit_red(&g_line, 20, CHECK_ONE);
    (void)goodline_kit_withdraw(&g_line, 20);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_GREEN_AGAIN);
    (void)goodline_kit_red(&g_line, 24, CHECK_ONE);
    check_span(test, 13, 24);
}

static void t_a_red_under_a_withdrawn_newest_build_is_a_question(ctest_t *test) {
    begin();
    (void)goodline_kit_green(&g_line, LATER);
    (void)goodline_kit_red(&g_line, 7, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_GREEN_AGAIN);
    (void)goodline_kit_withdraw(&g_line, LATER);
    check_span(test, GOOD, 7);
    begin();
    (void)goodline_kit_green(&g_line, LATER);
    (void)goodline_kit_withdraw(&g_line, LATER);
    (void)goodline_kit_red(&g_line, 7, CHECK_ONE);
    check_span(test, GOOD, 7);
}

static void t_an_older_tree_that_turns_red_gets_the_question(ctest_t *test) {
    begin();
    goodline_kit_land_to(&g_line, 30);
    (void)goodline_kit_green(&g_line, 14);
    (void)goodline_kit_withdraw(&g_line, 14);
    (void)goodline_kit_red(&g_line, 30, CHECK_ONE);
    check_span(test, 14, 30);
    (void)goodline_kit_red(&g_line, 14, CHECK_ONE);
    check_span(test, GOOD, 14);
}

static void t_a_green_17_landings_back_is_too_far(ctest_t *test) {
    begin();
    (void)goodline_kit_red(&g_line, LATER, CHECK_ONE);
    goodline_kit_land_to(&g_line, GOOD + 17);
    (void)goodline_kit_red(&g_line, GOOD + 16, CHECK_ONE);
    (void)goodline_kit_red(&g_line, GOOD + 17, CHECK_ONE);
    (void)goodline_kit_withdraw(&g_line, LATER);
    check_span(test, GOOD, GOOD + 16);
    (void)goodline_kit_withdraw(&g_line, GOOD + 16);
    check_span(test, GOOD + 1, GOOD + 17);
}

static void t_a_doubt_waits_for_a_landing_when_all_is_built(ctest_t *test) {
    begin();
    (void)goodline_kit_start(&g_line, LATER);
    (void)goodline_kit_withdraw(&g_line, GOOD);
    (void)goodline_kit_end(&g_line, LATER, 0, 0);
    (void)goodline_kit_red(&g_line, GOOD, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 0);
    CHECK(test, is_doubted());
    goodline_kit_land_to(&g_line, LATER + 1);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, goodline_next_build(&g_line)), GOODLINE_APPLIED);
    CHECK(test, !is_doubted());
    CHECK_EQ_U64(test, g_line.good, LATER + 1);
}

CTEST_SUITE("goodline_doubt",
            {"a_withdrawn_answer_marks_good_and_holds_it", t_a_withdrawn_answer_marks_good_and_holds_it},
            {"a_build_that_began_before_the_doubt_is_not_fresh", t_a_build_that_began_before_the_doubt_is_not_fresh},
            {"a_fresh_green_of_a_later_landing_moves_good", t_a_fresh_green_of_a_later_landing_moves_good},
            {"a_green_of_an_older_landing_ends_no_doubt", t_a_green_of_an_older_landing_ends_no_doubt},
            {"a_lost_build_is_asked_again", t_a_lost_build_is_asked_again},
            {"a_later_answer_that_is_withdrawn_moves_nothing", t_a_later_answer_that_is_withdrawn_moves_nothing},
            {"a_withdrawn_red_can_be_green", t_a_withdrawn_red_can_be_green},
            {"a_green_before_a_withdrawn_build_keeps_a_short_span", t_a_green_before_a_withdrawn_build_keeps_a_short_span},
            {"nothing_before_good_is_built_for_a_fault_under_it", t_nothing_before_good_is_built_for_a_fault_under_it},
            {"the_newest_green_wins_across_the_end_of_the_memory", t_the_newest_green_wins_across_the_end_of_the_memory},
            {"a_question_ends_with_its_withdrawn_red", t_a_question_ends_with_its_withdrawn_red},
            {"a_question_moves_from_a_withdrawn_red_to_the_next", t_a_question_moves_from_a_withdrawn_red_to_the_next},
            {"a_question_moves_from_a_withdrawn_red_to_an_older_one", t_a_question_moves_from_a_withdrawn_red_to_an_older_one},
            {"a_green_after_the_last_red_leaves_no_question", t_a_green_after_the_last_red_leaves_no_question},
            {"a_mark_stays_when_its_red_is_withdrawn", t_a_mark_stays_when_its_red_is_withdrawn},
            {"a_question_loses_its_withdrawn_older_tree", t_a_question_loses_its_withdrawn_older_tree},
            {"a_green_that_ended_a_mark_counts_after_a_withdrawal", t_a_green_that_ended_a_mark_counts_after_a_withdrawal},
            {"a_red_under_a_withdrawn_newest_build_is_a_question", t_a_red_under_a_withdrawn_newest_build_is_a_question},
            {"an_older_tree_that_turns_red_gets_the_question", t_an_older_tree_that_turns_red_gets_the_question},
            {"a_green_17_landings_back_is_too_far", t_a_green_17_landings_back_is_too_far},
            {"a_doubt_waits_for_a_landing_when_all_is_built", t_a_doubt_waits_for_a_landing_when_all_is_built})
