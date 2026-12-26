#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/moveover/moveover.h"
#include "lib/ds/moveover/tests/moveover_kit.h"

static void quiet(ctest_t *test, const moveover *book, uint32_t today, uint32_t wanted) {
    CHECK_EQ_U64(test, moveover_look(book, MOVEOVER_RUNS, today).quiet_days, wanted);
}

static void moves_after_114(ctest_t *test, moveover *book) {
    moveover_kit_refused(test, book, moveover_kit_wish(MOVEOVER_RUNS, 113), MOVEOVER_TOO_FEW_DAYS);
    moveover_kit_days(test, book, (moveover_kit_span){MOVEOVER_RUNS, 114, 114, 3});
    CHECK_EQ_U64(test, moveover_kit_move(book, MOVEOVER_RUNS, 114), MOVEOVER_APPLIED);
}

static void move_two(ctest_t *test, moveover *book) {
    for (moveover_part part = MOVEOVER_RUNS; part <= MOVEOVER_TICKETS; part++) {
        moveover_kit_days(test, book, (moveover_kit_span){part, 101, 107, 1});
        CHECK_EQ_U64(test, moveover_kit_move(book, part, 107), MOVEOVER_APPLIED);
    }
}

static void t_six_quiet_days_are_not_enough(ctest_t *test) {
    moveover book = {0};
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_RUNS, 101, 106, 3});
    quiet(test, &book, 106, 6);
    CHECK(test, !moveover_look(&book, MOVEOVER_RUNS, 106).may_move);
    moveover_kit_refused(test, &book, moveover_kit_wish(MOVEOVER_RUNS, 106), MOVEOVER_TOO_FEW_DAYS);
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_RUNS, 107, 107, 3});
    CHECK(test, moveover_look(&book, MOVEOVER_RUNS, 107).may_move);
    CHECK_EQ_U64(test, moveover_kit_move(&book, MOVEOVER_RUNS, 107), MOVEOVER_APPLIED);
    moveover_kit_writes(test, &book, MOVEOVER_RUNS, (moveover_pen){MOVEOVER_NEW_WAY, 1});
}

static void t_a_day_without_a_case_begins_again(ctest_t *test) {
    moveover book = {0};
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_RUNS, 101, 106, 3});
    CHECK_EQ_U64(test, moveover_kit_day(&book, MOVEOVER_RUNS, 107, (moveover_kit_figures){0, 0, 0}), MOVEOVER_APPLIED);
    quiet(test, &book, 107, 0);
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_RUNS, 108, 113, 3});
    moves_after_114(test, &book);
}

static void t_an_open_difference_begins_again(ctest_t *test) {
    moveover book = {0};
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_RUNS, 101, 105, 3});
    CHECK_EQ_U64(test, moveover_kit_day(&book, MOVEOVER_RUNS, 106, (moveover_kit_figures){5, 2, 2}), MOVEOVER_APPLIED);
    quiet(test, &book, 106, 6);
    CHECK_EQ_U64(test, moveover_kit_day(&book, MOVEOVER_RUNS, 107, (moveover_kit_figures){5, 2, 1}), MOVEOVER_APPLIED);
    quiet(test, &book, 107, 0);
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_RUNS, 108, 113, 3});
    moves_after_114(test, &book);
}

static void t_a_gap_of_one_day_begins_again(ctest_t *test) {
    moveover book = {0};
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_RUNS, 101, 106, 3});
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_RUNS, 108, 108, 3});
    quiet(test, &book, 108, 1);
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_RUNS, 109, 113, 3});
    moves_after_114(test, &book);
}

static void t_a_quiet_week_long_ago_does_not_count(ctest_t *test) {
    moveover book = {0};
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_RUNS, 101, 107, 3});
    quiet(test, &book, 106, 0);
    quiet(test, &book, 107, 7);
    quiet(test, &book, 108, 7);
    quiet(test, &book, 109, 0);
    quiet(test, &book, UINT32_MAX, 0);
    moveover_kit_refused(test, &book, moveover_kit_wish(MOVEOVER_RUNS, 109), MOVEOVER_TOO_FEW_DAYS);
    moveover_kit_refused(test, &book, moveover_kit_wish(MOVEOVER_RUNS, 106), MOVEOVER_TOO_FEW_DAYS);
    CHECK_EQ_U64(test, moveover_kit_move(&book, MOVEOVER_RUNS, 108), MOVEOVER_APPLIED);
}

static void t_the_landing_order_needs_a_hundred_answers(ctest_t *test) {
    moveover book = {0};
    moveover_view view;
    move_two(test, &book);
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_LANDING, 101, 106, 14});
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_LANDING, 107, 107, 15});
    view = moveover_look(&book, MOVEOVER_LANDING, 107);
    CHECK_EQ_U64(test, view.quiet_days, 7);
    CHECK_EQ_U64(test, view.compared, 99);
    CHECK_EQ_U64(test, view.compared_wanted, 100);
    CHECK(test, !view.may_move);
    moveover_kit_refused(test, &book, moveover_kit_wish(MOVEOVER_LANDING, 107), MOVEOVER_TOO_FEW_CASES);
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_LANDING, 108, 108, 1});
    CHECK_EQ_U64(test, moveover_kit_move(&book, MOVEOVER_LANDING, 108), MOVEOVER_APPLIED);
}

static void t_answers_of_a_loud_day_count_in_all(ctest_t *test) {
    moveover book = {0};
    moveover_view view;
    move_two(test, &book);
    CHECK_EQ_U64(test, moveover_kit_day(&book, MOVEOVER_LANDING, 101, (moveover_kit_figures){40, 1, 0}), MOVEOVER_APPLIED);
    moveover_kit_days(test, &book, (moveover_kit_span){MOVEOVER_LANDING, 102, 108, 10});
    view = moveover_look(&book, MOVEOVER_LANDING, 108);
    CHECK_EQ_U64(test, view.quiet_days, 7);
    CHECK_EQ_U64(test, view.compared, 110);
    CHECK_EQ_U64(test, moveover_kit_move(&book, MOVEOVER_LANDING, 108), MOVEOVER_APPLIED);
}

static void t_days_are_counted_side_by_side(ctest_t *test) {
    moveover book = {0};
    moveover_kit_all(test, &book);
    moveover_kit_writes(test, &book, MOVEOVER_RUNS, (moveover_pen){MOVEOVER_NEW_WAY, 1});
    moveover_kit_writes(test, &book, MOVEOVER_TICKETS, (moveover_pen){MOVEOVER_NEW_WAY, 2});
    moveover_kit_writes(test, &book, MOVEOVER_LANDING, (moveover_pen){MOVEOVER_NEW_WAY, 3});
    moveover_kit_writes(test, &book, MOVEOVER_CODE, (moveover_pen){MOVEOVER_NEW_WAY, 4});
}

CTEST_SUITE("moveover_days",
            {"six_quiet_days_are_not_enough", t_six_quiet_days_are_not_enough},
            {"a_day_without_a_case_begins_again", t_a_day_without_a_case_begins_again},
            {"an_open_difference_begins_again", t_an_open_difference_begins_again},
            {"a_gap_of_one_day_begins_again", t_a_gap_of_one_day_begins_again},
            {"a_quiet_week_long_ago_does_not_count", t_a_quiet_week_long_ago_does_not_count},
            {"the_landing_order_needs_a_hundred_answers", t_the_landing_order_needs_a_hundred_answers},
            {"answers_of_a_loud_day_count_in_all", t_answers_of_a_loud_day_count_in_all},
            {"days_are_counted_side_by_side", t_days_are_counted_side_by_side})
