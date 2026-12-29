#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/goodline/goodline.h"
#include "lib/ds/goodline/tests/goodline_kit.h"

enum { CHECK_ONE = GOODLINE_KIT_CHECK, FAR_LANDINGS = 64, FOUR_HOURS = 14400, NOON = 43200 };

static goodline g_line;
static goodline_red g_reds[GOODLINE_MARKS + 1];
static goodline_red g_owed[GOODLINE_NAMES + 1];

static const goodline_limits limits = {FAR_LANDINGS, FOUR_HOURS};

static void begin(uint32_t first, uint32_t newest) {
    memset(&g_line, 0, sizeof g_line);
    (void)goodline_kit_land(&g_line, first, GOODLINE_KIT_TIME);
    (void)goodline_kit_green(&g_line, first);
    goodline_kit_land_to(&g_line, newest);
}

static void t_sixteen_landings_and_no_more(ctest_t *test) {
    begin(1, 17);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 17);
    goodline_kit_land_to(&g_line, 18);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 17);
    CHECK_EQ_U64(test, goodline_kit_start(&g_line, 18), GOODLINE_TOO_FAR);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 17, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, GOODLINE_STEPS);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).landings[GOODLINE_STEPS - 1], 17);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 18);
}

static void t_what_lands_meanwhile_waits_for_the_next_build(ctest_t *test) {
    begin(1, 5);
    (void)goodline_kit_start(&g_line, 5);
    goodline_kit_land_to(&g_line, 8);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 0);
    (void)goodline_kit_end(&g_line, 5, 0, 0);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 8);
}

static void t_a_lost_build_is_no_step(ctest_t *test) {
    begin(1, 30);
    (void)goodline_kit_start(&g_line, 17);
    CHECK_EQ_U64(test, goodline_kit_lost(&g_line, 17), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 17);
}

static void t_the_first_build_is_the_newest(ctest_t *test) {
    memset(&g_line, 0, sizeof g_line);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 0);
    goodline_kit_land_to(&g_line, 40);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 40);
}

static void t_63_landings_behind_and_64(ctest_t *test) {
    begin(100, 163);
    CHECK_EQ_U64(test, goodline_look(&g_line, &limits, GOODLINE_KIT_TIME).good, 100);
    CHECK_EQ_U64(test, goodline_look(&g_line, &limits, GOODLINE_KIT_TIME).behind, 63);
    CHECK(test, !goodline_look(&g_line, &limits, GOODLINE_KIT_TIME).only_repairs);
    goodline_kit_land_to(&g_line, 164);
    CHECK_EQ_U64(test, goodline_look(&g_line, &limits, GOODLINE_KIT_TIME).behind, 64);
    CHECK(test, goodline_look(&g_line, &limits, GOODLINE_KIT_TIME).only_repairs);
    (void)goodline_kit_green(&g_line, 101);
    CHECK(test, !goodline_look(&g_line, &limits, GOODLINE_KIT_TIME).only_repairs);
}

static void t_landings_before_the_first_good_count_too(ctest_t *test) {
    memset(&g_line, 0, sizeof g_line);
    (void)goodline_kit_land(&g_line, 500, GOODLINE_KIT_TIME);
    goodline_kit_land_to(&g_line, 562);
    CHECK_EQ_U64(test, goodline_look(&g_line, &limits, GOODLINE_KIT_TIME).behind, 63);
    CHECK_EQ_U64(test, goodline_look(&g_line, &limits, GOODLINE_KIT_TIME).since_s, GOODLINE_KIT_TIME);
    CHECK(test, !goodline_look(&g_line, &limits, GOODLINE_KIT_TIME).only_repairs);
    goodline_kit_land_to(&g_line, 563);
    CHECK(test, goodline_look(&g_line, &limits, GOODLINE_KIT_TIME).only_repairs);
}

static void t_a_second_before_four_hours_and_four_hours(ctest_t *test) {
    begin(1, 1);
    CHECK(test, !goodline_look(&g_line, &limits, NOON + FOUR_HOURS).only_repairs);
    (void)goodline_kit_land(&g_line, 2, NOON);
    (void)goodline_kit_land(&g_line, 3, NOON + 1);
    CHECK_EQ_U64(test, goodline_look(&g_line, &limits, NOON).since_s, NOON);
    CHECK(test, !goodline_look(&g_line, &limits, NOON - 1).only_repairs);
    CHECK(test, !goodline_look(&g_line, &limits, NOON + FOUR_HOURS - 1).only_repairs);
    CHECK(test, goodline_look(&g_line, &limits, NOON + FOUR_HOURS).only_repairs);
    (void)goodline_kit_green(&g_line, 2);
    CHECK(test, !goodline_look(&g_line, &limits, NOON + FOUR_HOURS).only_repairs);
}

static void t_the_17th_red_holds_good_without_a_mark(ctest_t *test) {
    begin(1, 5);
    for (uint32_t index = 0; index <= GOODLINE_MARKS; index++) g_reds[index].check = CHECK_ONE + index;
    (void)goodline_kit_start(&g_line, 5);
    CHECK_EQ_U64(test, goodline_kit_end(&g_line, 5, g_reds, GOODLINE_MARKS + 1), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE + GOODLINE_MARKS - 1).state, GOODLINE_ASKED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE + GOODLINE_MARKS).state, GOODLINE_FREE);
    for (uint32_t index = 0; index < GOODLINE_MARKS; index++) (void)goodline_kit_clear(&g_line, CHECK_ONE + index, 5);
    CHECK_EQ_U64(test, g_line.good, 1);
    goodline_kit_land_to(&g_line, 6);
    (void)goodline_kit_red(&g_line, 6, CHECK_ONE + GOODLINE_MARKS);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE + GOODLINE_MARKS).state, GOODLINE_ASKED);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE + GOODLINE_MARKS).landings[0], 1);
}

static void t_a_place_that_gets_free_is_used_in_the_same_build(ctest_t *test) {
    begin(1, 5);
    for (uint32_t index = 0; index < GOODLINE_MARKS; index++) g_reds[index].check = CHECK_ONE + index;
    (void)goodline_kit_start(&g_line, 5);
    (void)goodline_kit_end(&g_line, 5, g_reds, GOODLINE_MARKS);
    goodline_kit_land_to(&g_line, 6);
    (void)goodline_kit_red(&g_line, 6, CHECK_ONE + GOODLINE_MARKS);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE + GOODLINE_MARKS).state, GOODLINE_ASKED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, CHECK_ONE).state, GOODLINE_FREE);
}

static void t_256_landings_are_remembered(ctest_t *test) {
    begin(1, GOODLINE_LANDINGS);
    CHECK(test, goodline_find(&g_line, 1) != 0);
    CHECK(test, goodline_find(&g_line, 0) == 0);
    goodline_kit_land_to(&g_line, GOODLINE_LANDINGS + 1);
    CHECK(test, goodline_find(&g_line, 1) == 0);
    CHECK_EQ_U64(test, goodline_find(&g_line, 2)->number, 2);
    CHECK_EQ_U64(test, goodline_find(&g_line, GOODLINE_LANDINGS + 1)->number, GOODLINE_LANDINGS + 1);
    CHECK_EQ_U64(test, g_line.good, 1);
    CHECK_EQ_U64(test, g_line.good_tree[0], 1);
}

static void t_a_good_that_fell_out_can_still_be_doubted(ctest_t *test) {
    begin(1, GOODLINE_LANDINGS + 1);
    CHECK_EQ_U64(test, goodline_kit_withdraw(&g_line, 1), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.doubted, 1);
    CHECK_EQ_U64(test, goodline_kit_withdraw(&g_line, 1), GOODLINE_NO_ANSWER);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 17);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 17), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, g_line.doubted, 0);
    CHECK_EQ_U64(test, g_line.good, 17);
}

static void t_the_oldest_known_landing_is_built_when_the_next_fell_out(ctest_t *test) {
    begin(1, GOODLINE_LANDINGS + 16);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 17);
    goodline_kit_land_to(&g_line, GOODLINE_LANDINGS + 20);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 21);
    CHECK_EQ_U64(test, goodline_look(&g_line, &limits, GOODLINE_KIT_TIME).since_s, GOODLINE_KIT_TIME + 20);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 21, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 1);
}

static void t_fifteen_landings_are_one_step_too(ctest_t *test) {
    begin(1, 16);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 16);
}

static void t_an_older_green_that_is_too_far_away_is_no_first_step(ctest_t *test) {
    begin(1, 9);
    (void)goodline_kit_red(&g_line, 9, CHECK_ONE);
    (void)goodline_kit_mark(&g_line, CHECK_ONE, 5);
    goodline_kit_land_to(&g_line, GOODLINE_LANDINGS + 39);
    CHECK_EQ_U64(test, goodline_kit_gone(&g_line, CHECK_ONE, 40), GOODLINE_APPLIED);
    goodline_kit_land_to(&g_line, GOODLINE_LANDINGS + 69);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 70);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 70, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 1);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).landings[0], 70);
}

static void t_a_forgotten_good_still_says_that_there_was_a_build(ctest_t *test) {
    begin(1, GOODLINE_LANDINGS + 1);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 17, CHECK_ONE), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 16);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).landings[0], 2);
}

static void t_the_first_step_is_a_landing_that_exists(ctest_t *test) {
    memset(&g_line, 0, sizeof g_line);
    (void)goodline_kit_land(&g_line, 500, GOODLINE_KIT_TIME);
    goodline_kit_land_to(&g_line, 509);
    (void)goodline_kit_owed(&g_line, 505, CHECK_ONE + 1);
    (void)goodline_kit_withdraw(&g_line, 505);
    (void)goodline_kit_red(&g_line, 509, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 10);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).landings[0], 500);
}

static void t_an_older_build_takes_no_step_back(ctest_t *test) {
    begin(1, 40);
    (void)goodline_kit_green(&g_line, 17);
    CHECK_EQ_U64(test, goodline_kit_green(&g_line, 2), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_next_build(&g_line), 33);
}

static void t_nothing_built_before_the_red_is_no_older_tree(ctest_t *test) {
    memset(&g_line, 0, sizeof g_line);
    goodline_kit_land_to(&g_line, 12);
    (void)goodline_kit_red(&g_line, 12, CHECK_ONE);
    (void)goodline_kit_red(&g_line, 7, CHECK_ONE);
    (void)goodline_kit_withdraw(&g_line, 12);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).count, 1);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).landings[0], 7);
}

static void t_a_newest_tree_with_a_17th_red_is_no_first_step_for_it(ctest_t *test) {
    enum { LAST = CHECK_ONE + GOODLINE_MARKS };
    begin(4, 9);
    for (uint32_t index = 0; index <= GOODLINE_MARKS; index++) g_reds[index].check = CHECK_ONE + index;
    (void)goodline_kit_start(&g_line, 9);
    (void)goodline_kit_end(&g_line, 9, g_reds, GOODLINE_MARKS + 1);
    (void)goodline_kit_clear(&g_line, CHECK_ONE, 9);
    CHECK_EQ_U64(test, goodline_kit_red(&g_line, 7, LAST), GOODLINE_APPLIED);
    CHECK_EQ_U64(test, goodline_kit_of(&g_line, LAST).state, GOODLINE_GREEN_AGAIN);
    goodline_kit_land_to(&g_line, 14);
    (void)goodline_kit_red(&g_line, 14, LAST);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, LAST).landings[0], 4);
}

static uint32_t first_step_after(uint32_t owed) {
    for (uint32_t index = 0; index < owed; index++) g_owed[index] = (goodline_red){.check = CHECK_ONE + 1 + index, .owed = true};
    (void)goodline_kit_start(&g_line, 9);
    (void)goodline_kit_end(&g_line, 9, g_owed, owed);
    goodline_kit_land_to(&g_line, 14);
    (void)goodline_kit_red(&g_line, 14, CHECK_ONE);
    return goodline_span_of(&g_line, CHECK_ONE).landings[0];
}

static void t_256_reds_without_a_mark_are_known_by_name(ctest_t *test) {
    begin(4, 9);
    CHECK_EQ_U64(test, first_step_after(GOODLINE_NAMES), 9);
    begin(4, 9);
    CHECK_EQ_U64(test, first_step_after(GOODLINE_NAMES + 1), 4);
}

static void t_a_name_that_no_landing_needs_makes_room(ctest_t *test) {
    begin(4, 9);
    (void)goodline_kit_owed(&g_line, 9, CHECK_ONE - 1);
    (void)goodline_kit_withdraw(&g_line, 9);
    CHECK_EQ_U64(test, first_step_after(GOODLINE_NAMES), 9);
}

static void t_a_withdrawn_answer_forgets_the_reds_without_a_name(ctest_t *test) {
    begin(4, 9);
    CHECK_EQ_U64(test, first_step_after(GOODLINE_NAMES + 1), 4);
    (void)goodline_kit_withdraw(&g_line, 14);
    (void)goodline_kit_withdraw(&g_line, 9);
    (void)goodline_kit_green(&g_line, 9);
    (void)goodline_kit_red(&g_line, 14, CHECK_ONE);
    CHECK_EQ_U64(test, goodline_span_of(&g_line, CHECK_ONE).landings[0], 9);
}

CTEST_SUITE("goodline_limits",
            {"sixteen_landings_and_no_more", t_sixteen_landings_and_no_more},
            {"what_lands_meanwhile_waits_for_the_next_build", t_what_lands_meanwhile_waits_for_the_next_build},
            {"a_lost_build_is_no_step", t_a_lost_build_is_no_step},
            {"the_first_build_is_the_newest", t_the_first_build_is_the_newest},
            {"63_landings_behind_and_64", t_63_landings_behind_and_64},
            {"landings_before_the_first_good_count_too", t_landings_before_the_first_good_count_too},
            {"a_second_before_four_hours_and_four_hours", t_a_second_before_four_hours_and_four_hours},
            {"the_17th_red_holds_good_without_a_mark", t_the_17th_red_holds_good_without_a_mark},
            {"a_place_that_gets_free_is_used_in_the_same_build", t_a_place_that_gets_free_is_used_in_the_same_build},
            {"256_landings_are_remembered", t_256_landings_are_remembered},
            {"a_good_that_fell_out_can_still_be_doubted", t_a_good_that_fell_out_can_still_be_doubted},
            {"the_oldest_known_landing_is_built_when_the_next_fell_out", t_the_oldest_known_landing_is_built_when_the_next_fell_out},
            {"fifteen_landings_are_one_step_too", t_fifteen_landings_are_one_step_too},
            {"an_older_green_that_is_too_far_away_is_no_first_step", t_an_older_green_that_is_too_far_away_is_no_first_step},
            {"a_forgotten_good_still_says_that_there_was_a_build", t_a_forgotten_good_still_says_that_there_was_a_build},
            {"the_first_step_is_a_landing_that_exists", t_the_first_step_is_a_landing_that_exists},
            {"an_older_build_takes_no_step_back", t_an_older_build_takes_no_step_back},
            {"nothing_built_before_the_red_is_no_older_tree", t_nothing_built_before_the_red_is_no_older_tree},
            {"a_newest_tree_with_a_17th_red_is_no_first_step_for_it", t_a_newest_tree_with_a_17th_red_is_no_first_step_for_it},
            {"256_reds_without_a_mark_are_known_by_name", t_256_reds_without_a_mark_are_known_by_name},
            {"a_name_that_no_landing_needs_makes_room", t_a_name_that_no_landing_needs_makes_room},
            {"a_withdrawn_answer_forgets_the_reds_without_a_name", t_a_withdrawn_answer_forgets_the_reds_without_a_name})
