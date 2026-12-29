#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/goodline/goodline.h"
#include "lib/ds/goodline/tests/goodline_kit.h"

enum { CHECK_ONE = GOODLINE_KIT_CHECK, SIGN = 9, LAST_BYTE = GOODLINE_TREE_BYTES - 1 };

static goodline g_line;
static goodline g_before;

static const goodline_limits limits = {64, 14400};

static void begin(uint32_t good, uint32_t newest) {
    memset(&g_line, 0, sizeof g_line);
    goodline_kit_land_to(&g_line, good);
    (void)goodline_kit_green(&g_line, good);
    goodline_kit_land_to(&g_line, newest);
}

static goodline_view look(void) {
    return goodline_look(&g_line, &limits, GOODLINE_KIT_TIME);
}

static void refused(ctest_t *test, goodline_rc answer, goodline_rc wanted) {
    CHECK_EQ_U64(test, answer, wanted);
    CHECK_EQ_MEM(test, &g_line, sizeof g_line, &g_before, sizeof g_before);
}

static void begin_with_a_jump(void) {
    begin(20, 23);
    (void)goodline_kit_outside(&g_line, 27);
}

static void t_a_state_from_outside_jumps_over_numbers(ctest_t *test) {
    static const uint32_t steps[] = {20, 21, 22, 23, 27};
    goodline_span span;
    begin_with_a_jump();
    for (uint32_t number = 24; number <= 26; number++) {
        CHECK(test, goodline_find(&g_line, number) == 0);
        CHECK_EQ_U64(test, goodline_kit_start(&g_line, number), GOODLINE_NO_SUCH_LANDING);
    }
    CHECK_EQ_U64(test, look().behind, 4);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 27);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 27, CHECK_ONE), GOODLINE_APPLIED);
    span = goodline_span_of(&g_line, CHECK_ONE);
    CHECK_EQ_MEM(test, span.landings, span.count * sizeof steps[0], steps, sizeof steps);
    for (uint32_t number = 24; number <= 26; number++) {
        CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_ONE, number), GOODLINE_OUTSIDE_SPAN);
        CHECK_EQ_U64(test, goodline_kit_since(&g_line, CHECK_ONE, 27, number), GOODLINE_OUTSIDE_SPAN);
    }
    CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_ONE, 27), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).fault, 27);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 23);
}

static void t_a_state_from_outside_is_a_landing(ctest_t *test) {
    begin_with_a_jump();
    CHECK_EQ_U64(test, goodline_find(&g_line, 27)->tree[0], 27);
    CHECK_EQ_U64(test, goodline_find(&g_line, 27)->time_s, GOODLINE_KIT_TIME + 23);
    CHECK_EQ_U64(test, goodline_find(&g_line, 27)->repair, 0);
    CHECK_EQ_U64(test, goodline_kit_land(&g_line, 27, 1), GOODLINE_NOT_THE_NEXT);
    CHECK_EQ_U64(test, goodline_kit_land(&g_line, 28, 1), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 27), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, look().good, 27);
    CHECK_EQ_U64(test, look().behind, 1);
}

static void t_a_state_from_outside_can_be_the_first(ctest_t *test) {
    memset(&g_line, 0, sizeof g_line);
    CHECK_EQ_U64(test, goodline_kit_outside(&g_line, 22), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, look().behind, 1);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 19, 0), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, look().behind, 1);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 22);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 22, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 2);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).landings[0], 19);
}

static void t_sixteen_landings_are_counted_without_the_gap(ctest_t *test) {
    begin(4, 10);
    (void)goodline_kit_outside(&g_line, 1000);
    goodline_kit_land_to(&g_line, 1012);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 1009);
    CHECK_EQ_U64(test, goodline_kit_start(&g_line, 1010), GOODLINE_TOO_FAR);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 1009, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, GOODLINE_STEPS);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).landings[0], 4);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).landings[7], 1000);
}

static void t_256_landings_are_remembered_across_a_gap(ctest_t *test) {
    begin(1, 200);
    (void)goodline_kit_outside(&g_line, 1000);
    goodline_kit_land_to(&g_line, 1055);
    CHECK(test, goodline_find(&g_line, 1) != 0);
    goodline_kit_land_to(&g_line, 1056);
    CHECK(test, goodline_find(&g_line, 1) == 0);
    for (uint32_t number = 2; number <= 200; number++) CHECK(test, goodline_find(&g_line, number) != 0);
    CHECK_EQ_U64(test, look().behind, 256);
    CHECK_EQ_U64(test, look().since_s, GOODLINE_KIT_TIME + 1);
}

static void t_good_goes_back_and_forward_again(ctest_t *test) {
    begin(13, 19);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 18), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 13, 0), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, look().good, 13);
    CHECK_EQ_U64(test, look().behind, 6);
    CHECK_EQ_U64(test, look().since_s, GOODLINE_KIT_TIME + 13);
    CHECK_EQ_U64(test, g_line.good_tree[0], 13);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 19);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 19), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, look().good, 19);
    CHECK_EQ_U64(test, look().behind, 0);
    CHECK_EQ_U64(test, g_line.good_tree[0], 19);
}

static void t_a_green_answer_from_before_the_move_still_counts(ctest_t *test) {
    begin(13, 19);
    (void)goodline_kit_green(&g_line, 18);
    (void)goodline_kit_good(&g_line, 13, 0);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 19, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, look().good, 18);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).landings[0], 18);
}

static void t_good_can_stay_or_stand_between_two_landings(ctest_t *test) {
    begin_with_a_jump();
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 20, 0), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, look().good, 20);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 25, SIGN), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, look().behind, 1);
    CHECK_EQ_U64(test, goodline_kit_withdraw(&g_line, 25), GOODLINE_NO_SUCH_LANDING);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 27, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 2);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).landings[0], 25);
    CHECK_EQ_U64(test, goodline_kit_mark(&g_line, CHECK_ONE, 25), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).fault, 0);
}

static void t_good_moves_to_a_landing_that_is_forgotten(ctest_t *test) {
    begin(290, 300);
    CHECK(test, goodline_find(&g_line, 20) == 0);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 20, SIGN), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, look().good, 20);
    CHECK_EQ_U64(test, look().behind, 280);
    CHECK_EQ_U64(test, look().since_s, GOODLINE_KIT_TIME + 44);
    CHECK_EQ_U64(test, g_line.good_tree[LAST_BYTE], SIGN);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 300);
    CHECK_EQ_U64(test, goodline_kit_withdraw(&g_line, 20), GOODLINE_APPLIED);
    CHECK(test, look().doubted);
    CHECK_EQ_U64(test, goodline_kit_withdraw(&g_line, 20), GOODLINE_NO_ANSWER);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 300), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, look().good, 300);
}

static void t_good_before_all_landings_is_behind_all_of_them(ctest_t *test) {
    memset(&g_line, 0, sizeof g_line);
    (void)goodline_kit_land(&g_line, 500, GOODLINE_KIT_TIME);
    goodline_kit_land_to(&g_line, 799);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 7, 0), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, look().behind, 300);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 543, 0), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, look().behind, 256);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 542, 0), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, look().behind, 257);
}

static void t_a_move_by_hand_ends_the_doubt(ctest_t *test) {
    begin(13, 19);
    (void)goodline_kit_withdraw(&g_line, 13);
    CHECK(test, look().doubted);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 12, 0), GOODLINE_APPLIED);
    CHECK(test, !look().doubted);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 19);
    begin(13, 19);
    (void)goodline_kit_withdraw(&g_line, 13);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 13, 0), GOODLINE_APPLIED);
    CHECK(test, !look().doubted);
}

static void t_good_by_hand_can_be_doubted_again(ctest_t *test) {
    begin(13, 19);
    (void)goodline_kit_green(&g_line, 18);
    (void)goodline_kit_good(&g_line, 13, 0);
    CHECK_EQ_U64(test, goodline_kit_withdraw(&g_line, 18), GOODLINE_APPLIED);
    CHECK(test, !look().doubted);
    CHECK_EQ_U64(test, goodline_kit_withdraw(&g_line, 13), GOODLINE_APPLIED);
    CHECK(test, look().doubted);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 13);
}

static void t_a_landing_is_built_at_most_16_after_good(ctest_t *test) {
    begin(4, 60);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 20);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 30, 0), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 46);
    CHECK_EQ_U64(test, goodline_kit_start(&g_line, 47), GOODLINE_TOO_FAR);
    memset(&g_line, 0, sizeof g_line);
    goodline_kit_land_to(&g_line, 20);
    (void)goodline_kit_good(&g_line, 0, SIGN);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 16);
}

static void t_a_number_that_does_not_fit_moves_nothing(ctest_t *test) {
    begin_with_a_jump();
    memcpy(&g_before, &g_line, sizeof g_before);
    refused(test, goodline_kit_outside(&g_line, 27), GOODLINE_OLD_LATEST);
    refused(test, goodline_kit_outside(&g_line, 25), GOODLINE_OLD_LATEST);
    refused(test, goodline_kit_outside(&g_line, 0), GOODLINE_OLD_LATEST);
    refused(test, goodline_kit_good(&g_line, 28, 0), GOODLINE_ABOVE_LATEST);
    CHECK_EQ_U64(test, goodline_kit_good(&g_line, 27, 0), GOODLINE_APPLIED);
    memset(&g_line, 0, sizeof g_line);
    memset(&g_before, 0, sizeof g_before);
    refused(test, goodline_kit_outside(&g_line, 0), GOODLINE_OLD_LATEST);
    refused(test, goodline_kit_good(&g_line, 1, 0), GOODLINE_ABOVE_LATEST);
}

CTEST_SUITE("goodline_outside",
            {"a_state_from_outside_jumps_over_numbers", t_a_state_from_outside_jumps_over_numbers},
            {"a_state_from_outside_is_a_landing", t_a_state_from_outside_is_a_landing},
            {"a_state_from_outside_can_be_the_first", t_a_state_from_outside_can_be_the_first},
            {"sixteen_landings_are_counted_without_the_gap", t_sixteen_landings_are_counted_without_the_gap},
            {"256_landings_are_remembered_across_a_gap", t_256_landings_are_remembered_across_a_gap},
            {"good_goes_back_and_forward_again", t_good_goes_back_and_forward_again},
            {"a_green_answer_from_before_the_move_still_counts", t_a_green_answer_from_before_the_move_still_counts},
            {"good_can_stay_or_stand_between_two_landings", t_good_can_stay_or_stand_between_two_landings},
            {"good_moves_to_a_landing_that_is_forgotten", t_good_moves_to_a_landing_that_is_forgotten},
            {"good_before_all_landings_is_behind_all_of_them", t_good_before_all_landings_is_behind_all_of_them},
            {"a_move_by_hand_ends_the_doubt", t_a_move_by_hand_ends_the_doubt},
            {"good_by_hand_can_be_doubted_again", t_good_by_hand_can_be_doubted_again},
            {"a_landing_is_built_at_most_16_after_good", t_a_landing_is_built_at_most_16_after_good},
            {"a_number_that_does_not_fit_moves_nothing", t_a_number_that_does_not_fit_moves_nothing})
