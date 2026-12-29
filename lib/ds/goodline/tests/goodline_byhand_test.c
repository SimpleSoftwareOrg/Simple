#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/goodline/goodline.h"
#include "lib/ds/goodline/tests/goodline_kit.h"

enum { CHECK_ONE = GOODLINE_KIT_CHECK, CHECK_TWO = GOODLINE_KIT_OTHER, SIGN = 9, OTHER_SIGN = 8, LAST_BYTE = GOODLINE_TREE_BYTES - 1 };

static goodline g_line;

static const goodline_limits limits = {64, 14400};

static void begin(uint32_t good, uint32_t newest) {
    memset(&g_line, 0, sizeof g_line);
    goodline_kit_land_to(&g_line, good);
    (void)goodline_kit_green(&g_line, good);
    goodline_kit_land_to(&g_line, newest);
}

static void check_span(ctest_t *test, uint32_t older, uint32_t asked, uint8_t sign) {
    goodline_span span = goodline_span_of(&g_line, CHECK_ONE);
    CHECK_EQ_U64(test, span.count, asked - older + 1u);
    for (uint32_t step = 0; step < span.count; step++) CHECK_EQ_U64(test, span.landings[step], older + step);
    CHECK_EQ_U64(test, span.older_tree[0], older % 256);
    CHECK_EQ_U64(test, span.older_tree[LAST_BYTE], sign);
}

static void t_good_on_number_0_is_not_no_good(ctest_t *test) {
    memset(&g_line, 0, sizeof g_line);
    CHECK(test, !goodline_look(&g_line, &limits, 0).has_good);
    goodline_kit_land_to(&g_line, 3);
    CHECK(test, !goodline_look(&g_line, &limits, 0).has_good);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 0, SIGN), GOODLINE_APPLIED);
    CHECK(test, goodline_look(&g_line, &limits, 0).has_good);
    CHECK_EQ_U64(test, goodline_look(&g_line, &limits, 0).good, 0);
    CHECK_EQ_U64(test, goodline_look(&g_line, &limits, 0).behind, 3);
    CHECK_EQ_U64(test, g_line.good_tree[LAST_BYTE], SIGN);
    CHECK_EQ_U64(test, goodline_kit_withdraw(&g_line, 0), GOODLINE_NO_SUCH_LANDING);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 3, CHECK_ONE), GOODLINE_APPLIED);
    check_span(test, 0, 3, SIGN);
    CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_ONE, 1), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).fault, 1);
}

static void t_the_step_on_number_0_blames_nobody(ctest_t *test) {
    memset(&g_line, 0, sizeof g_line);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 0, SIGN), GOODLINE_APPLIED);
    CHECK(test, goodline_look(&g_line, &limits, 0).has_good);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 0);
    goodline_kit_land_to(&g_line, 2);
    (void)goodline_kit_red(&g_line, 2, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_since(&g_line, CHECK_ONE, 2, 3), GOODLINE_OUTSIDE_SPAN);
    CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_ONE, 0), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_MARKED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).fault, 0);
}

static void t_a_question_without_an_older_tree_gets_good_on_0(ctest_t *test) {
    memset(&g_line, 0, sizeof g_line);
    goodline_kit_land_to(&g_line, 7);
    (void)goodline_kit_red(&g_line, 7, CHECK_ONE);
    check_span(test, 7, 7, 0);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 0, SIGN), GOODLINE_APPLIED);
    check_span(test, 0, 7, SIGN);
}

static void t_a_question_begins_at_good_after_the_move(ctest_t *test) {
    begin(4, 14);
    (void)goodline_kit_red(&g_line, 14, CHECK_ONE);
    check_span(test, 4, 14, 0);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 9, SIGN), GOODLINE_APPLIED);
    check_span(test, 9, 14, SIGN);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).older, 9);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 2, OTHER_SIGN), GOODLINE_APPLIED);
    check_span(test, 9, 14, SIGN);
}

static void t_the_next_question_begins_at_good(ctest_t *test) {
    begin(4, 14);
    (void)goodline_kit_good(&g_line, 9, SIGN);
    (void)goodline_kit_red(&g_line, 14, CHECK_ONE);
    check_span(test, 9, 14, SIGN);
    begin(4, 14);
    (void)goodline_kit_good(&g_line, 2, SIGN);
    (void)goodline_kit_red(&g_line, 14, CHECK_ONE);
    check_span(test, 4, 14, 0);
}

static void t_the_tree_of_the_fact_counts(ctest_t *test) {
    begin(4, 9);
    (void)goodline_kit_red(&g_line, 9, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 4, SIGN), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good_tree[0], 4);
    CHECK_EQ_U64(test, g_line.good_tree[LAST_BYTE], SIGN);
    CHECK_EQ_U64(test, goodline_find(&g_line, 4)->tree[LAST_BYTE], 0);
    check_span(test, 4, 9, SIGN);
    CHECK_EQ_U64(test, goodline_kit_withdraw(&g_line, 4), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.doubted, 0);
    check_span(test, 4, 9, SIGN);
    begin(4, 9);
    (void)goodline_kit_good(&g_line, 4, SIGN);
    (void)goodline_kit_red(&g_line, 9, CHECK_ONE);
    check_span(test, 4, 9, SIGN);
}

static void t_a_question_keeps_its_older_tree_when_good_goes_on(ctest_t *test) {
    begin(4, 14);
    (void)goodline_kit_good(&g_line, 9, SIGN);
    (void)goodline_kit_red(&g_line, 14, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 11), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 11);
    check_span(test, 9, 14, SIGN);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 9, CHECK_ONE), GOODLINE_APPLIED);
    check_span(test, 9, 14, SIGN);
}

static void t_a_red_that_is_not_after_good_is_no_question(ctest_t *test) {
    begin(4, 20);
    (void)goodline_kit_red(&g_line, 9, CHECK_ONE);
    (void)goodline_kit_red(&g_line, 20, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 12, SIGN), GOODLINE_APPLIED);
    check_span(test, 12, 20, SIGN);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 20, SIGN), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 0);
    CHECK_EQ_U64(test, goodline_find(&g_line, 9)->red_marks, 1);
    goodline_kit_land_to(&g_line, 23);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 23, CHECK_ONE), GOODLINE_APPLIED);
    check_span(test, 20, 23, SIGN);
}

static void t_a_late_red_that_is_not_after_good_is_no_question(ctest_t *test) {
    begin(4, 14);
    (void)goodline_kit_start(&g_line, 9);
    (void)goodline_kit_good(&g_line, 9, SIGN);
    CHECK_EQ_U64(test, goodline_kit_end(&g_line, 9, &(goodline_red){.check = CHECK_ONE}, 1), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 0);
    CHECK_EQ_U64(test, g_line.good, 9);
    (void)goodline_kit_good(&g_line, 11, SIGN);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 10, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 0);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 14, CHECK_ONE), GOODLINE_APPLIED);
    check_span(test, 11, 14, SIGN);
}

static void t_good_whose_own_tree_is_red_is_no_older_tree(ctest_t *test) {
    begin(4, 14);
    (void)goodline_kit_red(&g_line, 9, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 9, 0), GOODLINE_APPLIED);
    check_span(test, 4, 9, 0);
    begin(4, 14);
    (void)goodline_kit_good(&g_line, 9, 0);
    (void)goodline_kit_red(&g_line, 14, CHECK_ONE);
    check_span(test, 9, 14, 0);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 9, CHECK_ONE), GOODLINE_APPLIED);
    check_span(test, 4, 9, 0);
}

static void t_a_doubted_good_is_no_older_tree(ctest_t *test) {
    begin(4, 14);
    (void)goodline_kit_green(&g_line, 9);
    (void)goodline_kit_good(&g_line, 9, 0);
    (void)goodline_kit_red(&g_line, 14, CHECK_ONE);
    check_span(test, 9, 14, 0);
    CHECK_EQ_U64(test, goodline_kit_withdraw(&g_line, 9), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.doubted, 1);
    check_span(test, 4, 14, 0);
}

static void t_a_later_green_is_nearer_than_good(ctest_t *test) {
    begin(4, 14);
    (void)goodline_kit_red(&g_line, 14, CHECK_ONE);
    (void)goodline_kit_green(&g_line, 11);
    check_span(test, 4, 14, 0);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 9, SIGN), GOODLINE_APPLIED);
    check_span(test, 11, 14, 0);
}

static void t_good_17_landings_back_is_too_far(ctest_t *test) {
    memset(&g_line, 0, sizeof g_line);
    goodline_kit_land_to(&g_line, 18);
    (void)goodline_kit_red(&g_line, 18, CHECK_ONE);
    check_span(test, 18, 18, 0);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 1, SIGN), GOODLINE_APPLIED);
    check_span(test, 2, 18, 0);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 2, SIGN), GOODLINE_APPLIED);
    check_span(test, 2, 18, SIGN);
}

static void t_a_question_about_forgotten_landings_is_cut(ctest_t *test) {
    begin(4, 14);
    (void)goodline_kit_red(&g_line, 14, CHECK_ONE);
    goodline_kit_land_to(&g_line, 14 + GOODLINE_LANDINGS);
    CHECK(test, goodline_find(&g_line, 14) == 0);
    check_span(test, 4, 14, 0);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 9, SIGN), GOODLINE_APPLIED);
    check_span(test, 9, 14, SIGN);
}

static void t_a_red_on_the_tree_where_the_mark_went_is_no_older_tree(ctest_t *test) {
    begin(4, 9);
    (void)goodline_kit_red(&g_line, 9, CHECK_ONE);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 7);
    goodline_kit_land_to(&g_line, 14);
    (void)goodline_kit_gone(&g_line, CHECK_ONE, 11);
    (void)goodline_kit_red(&g_line, 11, CHECK_ONE);
    check_span(test, 11, 11, 0);
    (void)goodline_kit_good(&g_line, 12, 0);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 14, CHECK_ONE), GOODLINE_APPLIED);
    check_span(test, 12, 14, 0);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 12, CHECK_ONE), GOODLINE_APPLIED);
    check_span(test, 4, 9, 0);
}

static void t_a_question_that_a_move_ended_is_asked_again(ctest_t *test) {
    begin(4, 20);
    (void)goodline_kit_red(&g_line, 14, CHECK_ONE);
    (void)goodline_kit_good(&g_line, 14, SIGN);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 0);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 4, 0), GOODLINE_APPLIED);
    check_span(test, 4, 14, 0);
    (void)goodline_kit_good(&g_line, 14, SIGN);
    (void)goodline_kit_good(&g_line, 17, SIGN);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 0);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 9, OTHER_SIGN), GOODLINE_APPLIED);
    check_span(test, 9, 14, OTHER_SIGN);
    CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_ONE, 14), GOODLINE_APPLIED);
}

static void begin_after_a_mark(uint32_t gone) {
    begin(4, 9);
    (void)goodline_kit_red(&g_line, 9, CHECK_ONE);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 7);
    goodline_kit_land_to(&g_line, 14);
    (void)goodline_kit_gone(&g_line, CHECK_ONE, gone);
}

static void red_while_good_is_ahead(ctest_t *test, uint32_t landing, uint32_t ahead) {
    CHECK_EQ_U64(test, goodline_kit_start(&g_line, landing), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, ahead, SIGN), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_end(&g_line, landing, &(goodline_red){.check = CHECK_ONE}, 1), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 0);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 4, 0), GOODLINE_APPLIED);
}

static void t_a_late_red_after_a_mark_is_asked_when_good_comes_back(ctest_t *test) {
    begin_after_a_mark(11);
    red_while_good_is_ahead(test, 14, 14);
    check_span(test, 11, 14, 0);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 0);
    CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_ONE, 14), GOODLINE_APPLIED);
}

static void t_a_late_red_where_the_mark_went_is_asked_when_good_comes_back(ctest_t *test) {
    begin_after_a_mark(11);
    red_while_good_is_ahead(test, 11, 14);
    check_span(test, 4, 9, 0);
    begin_after_a_mark(11);
    red_while_good_is_ahead(test, 11, 11);
    check_span(test, 4, 9, 0);
}

static void t_a_move_back_to_a_red_tree_asks_again(ctest_t *test) {
    begin(4, 14);
    (void)goodline_kit_red(&g_line, 14, CHECK_ONE);
    (void)goodline_kit_good(&g_line, 14, SIGN);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 0);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 14, 0), GOODLINE_APPLIED);
    check_span(test, 4, 14, 0);
}

static void t_a_move_back_asks_nothing_about_an_old_red(ctest_t *test) {
    begin(4, 14);
    (void)goodline_kit_owed(&g_line, 14, CHECK_ONE);
    (void)goodline_kit_red(&g_line, 9, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 0);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 2, SIGN), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 0);
}

static void t_a_move_back_keeps_the_tree_where_the_mark_went(ctest_t *test) {
    begin(4, 9);
    (void)goodline_kit_red(&g_line, 9, CHECK_ONE);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 7);
    goodline_kit_land_to(&g_line, 14);
    (void)goodline_kit_gone(&g_line, CHECK_ONE, 11);
    (void)goodline_kit_withdraw(&g_line, 9);
    (void)goodline_kit_good(&g_line, 11, SIGN);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 2, SIGN), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 14, CHECK_ONE), GOODLINE_APPLIED);
    check_span(test, 11, 14, 0);
}

static void t_marks_and_answers_stay(ctest_t *test) {
    begin(4, 14);
    (void)goodline_kit_red(&g_line, 14, CHECK_ONE);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 11);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 2, SIGN), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_MARKED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).fault, 11);
    CHECK_EQ_U64(test, goodline_find(&g_line, 14)->answer, GOODLINE_BUILT);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 10);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 10, CHECK_TWO), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.good, 4);
}

CTEST_SUITE("goodline_byhand",
            {"good_on_number_0_is_not_no_good", t_good_on_number_0_is_not_no_good},
            {"the_step_on_number_0_blames_nobody", t_the_step_on_number_0_blames_nobody},
            {"a_question_without_an_older_tree_gets_good_on_0", t_a_question_without_an_older_tree_gets_good_on_0},
            {"a_question_begins_at_good_after_the_move", t_a_question_begins_at_good_after_the_move},
            {"the_next_question_begins_at_good", t_the_next_question_begins_at_good},
            {"the_tree_of_the_fact_counts", t_the_tree_of_the_fact_counts},
            {"a_question_keeps_its_older_tree_when_good_goes_on", t_a_question_keeps_its_older_tree_when_good_goes_on},
            {"a_red_that_is_not_after_good_is_no_question", t_a_red_that_is_not_after_good_is_no_question},
            {"a_late_red_that_is_not_after_good_is_no_question", t_a_late_red_that_is_not_after_good_is_no_question},
            {"good_whose_own_tree_is_red_is_no_older_tree", t_good_whose_own_tree_is_red_is_no_older_tree},
            {"a_doubted_good_is_no_older_tree", t_a_doubted_good_is_no_older_tree},
            {"a_later_green_is_nearer_than_good", t_a_later_green_is_nearer_than_good},
            {"good_17_landings_back_is_too_far", t_good_17_landings_back_is_too_far},
            {"a_question_about_forgotten_landings_is_cut", t_a_question_about_forgotten_landings_is_cut},
            {"a_red_on_the_tree_where_the_mark_went_is_no_older_tree", t_a_red_on_the_tree_where_the_mark_went_is_no_older_tree},
            {"a_question_that_a_move_ended_is_asked_again", t_a_question_that_a_move_ended_is_asked_again},
            {"a_late_red_after_a_mark_is_asked_when_good_comes_back", t_a_late_red_after_a_mark_is_asked_when_good_comes_back},
            {"a_late_red_where_the_mark_went_is_asked_when_good_comes_back", t_a_late_red_where_the_mark_went_is_asked_when_good_comes_back},
            {"a_move_back_to_a_red_tree_asks_again", t_a_move_back_to_a_red_tree_asks_again},
            {"a_move_back_asks_nothing_about_an_old_red", t_a_move_back_asks_nothing_about_an_old_red},
            {"a_move_back_keeps_the_tree_where_the_mark_went", t_a_move_back_keeps_the_tree_where_the_mark_went},
            {"marks_and_answers_stay", t_marks_and_answers_stay})
