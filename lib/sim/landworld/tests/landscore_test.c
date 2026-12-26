#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/landworld/landscore.h"
#include "lib/sim/landworld/tests/landworld_kit.h"

enum { FIRST = 0, SECOND = 1, THIRD = 2 };

static landscore score;

static void plant(uint32_t change, landworld_effect effect, uint16_t partner) {
    kit_plan.changes[change].effect = effect;
    kit_plan.changes[change].check = KIT_TOP;
    kit_plan.changes[change].partner = partner;
}

static bool start(void) {
    memset(&score, 0, sizeof score);
    return kit_start_small();
}

static bool land(uint16_t change, uint32_t now_s) {
    const landworld_stack stack = kit_stack(1, &change);
    if (!landworld_advance(&kit_world, now_s) || !landscore_landed(&score, &kit_world, &stack)) return false;
    return landworld_move_main(&kit_world, &stack, now_s) == LANDWORLD_OK;
}

static void t_a_right_return_is_not_wrong_blame(ctest_t *test) {
    kit_plan_small();
    plant(FIRST, LANDWORLD_BREAKS, 0);
    plant(THIRD, LANDWORLD_BREAKS_WITH, SECOND);
    CHECK(test, start());
    CHECK(test, landscore_sent_back(&score, &kit_world, FIRST));
    CHECK(test, land(THIRD, KIT_LATEST_S));
    CHECK(test, landscore_sent_back(&score, &kit_world, SECOND));
    CHECK_EQ_U64(test, score.sent_back, 2);
    CHECK_EQ_U64(test, score.wrongly_sent_back, 0);
}

static void t_a_return_for_a_broken_main_is(ctest_t *test) {
    kit_plan_small();
    plant(FIRST, LANDWORLD_BREAKS_UNTIL, KIT_CHANGES - 2);
    kit_plan.changes[FIRST].outside = true;
    plant(SECOND, LANDWORLD_BREAKS, 0);
    CHECK(test, start());
    CHECK(test, landscore_sent_back(&score, &kit_world, SECOND));
    CHECK_EQ_U64(test, score.wrongly_sent_back, 1);
    CHECK(test, landscore_sent_back(&score, &kit_world, THIRD));
    CHECK_EQ_U64(test, score.wrongly_sent_back, 2);
    CHECK_EQ_U64(test, score.sent_back, 2);
}

static void t_a_pair_red_only_together(ctest_t *test) {
    kit_plan_small();
    plant(SECOND, LANDWORLD_BREAKS_WITH, FIRST);
    CHECK(test, start());
    CHECK(test, landscore_sent_back(&score, &kit_world, SECOND));
    CHECK_EQ_U64(test, score.wrongly_sent_back, 1);
    CHECK(test, start() && land(FIRST, KIT_LATEST_S));
    CHECK(test, landscore_sent_back(&score, &kit_world, SECOND));
    CHECK_EQ_U64(test, score.sent_back, 1);
    CHECK_EQ_U64(test, score.wrongly_sent_back, 0);
}

static void t_a_landing_that_breaks_main_is_wrong(ctest_t *test) {
    const landworld_stack pair = kit_stack(2, (const uint16_t[]){FIRST, SECOND});
    kit_plan_small();
    plant(SECOND, LANDWORLD_BREAKS_WITH, FIRST);
    CHECK(test, start() && land(FIRST, KIT_LATEST_S));
    CHECK_EQ_U64(test, score.wrong_landings, 0);
    CHECK(test, land(SECOND, KIT_LATEST_S));
    CHECK_EQ_U64(test, score.wrong_landings, 1);
    CHECK(test, land(THIRD, KIT_LATEST_S));
    CHECK_EQ_U64(test, score.wrong_landings, 1);
    CHECK(test, start() && landscore_landed(&score, &kit_world, &pair));
    CHECK_EQ_U64(test, score.wrong_landings, 1);
    CHECK_EQ_U64(test, score.landed, 2);
}

static void t_a_landing_on_a_check_that_is_red_already_is_not_wrong(ctest_t *test) {
    kit_plan_small();
    plant(FIRST, LANDWORLD_BREAKS, 0);
    plant(SECOND, LANDWORLD_BREAKS, 0);
    CHECK(test, start() && land(FIRST, KIT_LATEST_S));
    CHECK_EQ_U64(test, score.wrong_landings, 1);
    CHECK(test, land(SECOND, KIT_LATEST_S));
    CHECK_EQ_U64(test, score.wrong_landings, 1);
    CHECK_EQ_U64(test, score.landed, 2);
}

static void t_the_harmless_half_of_a_pair_is_wrong_when_it_lands_last(ctest_t *test) {
    kit_plan_small();
    plant(SECOND, LANDWORLD_BREAKS_WITH, FIRST);
    CHECK(test, start() && land(SECOND, KIT_LATEST_S));
    CHECK_EQ_U64(test, score.wrong_landings, 0);
    CHECK(test, land(FIRST, KIT_LATEST_S));
    CHECK_EQ_U64(test, score.wrong_landings, 1);
}

static void t_a_landing_that_makes_a_check_unsteady_is_counted_apart(ctest_t *test) {
    kit_plan_small();
    plant(SECOND, LANDWORLD_UNSTEADIES, 0);
    CHECK(test, start() && land(FIRST, KIT_LATEST_S));
    CHECK_EQ_U64(test, score.landed_unsteady, 0);
    CHECK(test, land(SECOND, KIT_LATEST_S));
    CHECK_EQ_U64(test, score.landed_unsteady, 1);
    CHECK_EQ_U64(test, score.wrong_landings, 0);
}

static void check_waits(ctest_t *test, uint32_t median_s, uint32_t most_s, uint32_t longest_s) {
    CHECK(test, landworld_advance(&kit_world, 1030));
    landscore_end(&score, &kit_world);
    CHECK_EQ_U64(test, score.wait_median_s, median_s);
    CHECK_EQ_U64(test, score.wait_90th_s, most_s);
    CHECK_EQ_U64(test, score.wait_longest_s, longest_s);
}

static void t_a_wrong_return_makes_the_wait_longer(ctest_t *test) {
    kit_plan_small();
    plant(THIRD, LANDWORLD_BREAKS, 0);
    CHECK(test, start() && land(SECOND, 320) && land(FIRST, 410));
    CHECK(test, landscore_sent_back(&score, &kit_world, THIRD));
    check_waits(test, 300, 400, 400);
    plant(THIRD, LANDWORLD_HARMLESS, 0);
    CHECK(test, start() && land(SECOND, 320) && land(FIRST, 410));
    CHECK(test, landscore_sent_back(&score, &kit_world, THIRD));
    check_waits(test, 400, 1000, 1000);
}

static void t_the_90th_of_100_of_ten_waits_is_the_ninth(ctest_t *test) {
    kit_plan_small();
    CHECK(test, start());
    for (uint16_t change = 0; change < 10; change++) CHECK(test, land(change, KIT_LATEST_S + change));
    check_waits(test, 145, 181, 190);
}

static void t_what_was_neither_landed_nor_sent_back(ctest_t *test) {
    kit_plan_small();
    kit_plan.changes[3].leaves_s = KIT_LATEST_S;
    kit_plan.changes[4].leaves_s = KIT_LATEST_S + 1;
    kit_plan.changes[5].arrives_s = KIT_LATEST_S + 1;
    kit_plan.changes[6].outside = true;
    CHECK(test, start() && land(FIRST, KIT_LATEST_S));
    CHECK(test, landscore_sent_back(&score, &kit_world, SECOND));
    landscore_end(&score, &kit_world);
    CHECK_EQ_U64(test, score.taken_back, 1);
    CHECK_EQ_U64(test, score.left_over, KIT_CHANGES - 5);
}

static void feed_work(void) {
    static const landworld_answer build = {.work_s = 100};
    static const landworld_answer run = {.work_s = 7};
    for (uint32_t count = 0; count < 3; count++) landscore_built(&score, &build);
    landscore_ran(&score, &run);
    landscore_end(&score, &kit_world);
}

static void t_work_and_builds_for_each_landed_change(ctest_t *test) {
    kit_plan_small();
    CHECK(test, start());
    feed_work();
    CHECK_EQ_U64(test, score.builds_each_permille, 0);
    CHECK(test, start() && land(FIRST, KIT_LATEST_S) && land(SECOND, KIT_LATEST_S));
    feed_work();
    CHECK_EQ_U64(test, score.builds_each_permille, 1500);
    CHECK_EQ_U64(test, score.build_work_each_s, 150);
    CHECK_EQ_U64(test, score.runs, 1);
    CHECK_EQ_U64(test, score.run_work_s, 7);
}

static void t_a_change_counts_once(ctest_t *test) {
    const landworld_stack stack = kit_stack(1, (const uint16_t[]){FIRST});
    kit_plan_small();
    CHECK(test, start() && landscore_landed(&score, &kit_world, &stack));
    CHECK(test, !landscore_landed(&score, &kit_world, &stack) && !landscore_sent_back(&score, &kit_world, FIRST));
    CHECK(test, landscore_sent_back(&score, &kit_world, SECOND) && !landscore_sent_back(&score, &kit_world, SECOND));
    CHECK(test, !landscore_sent_back(&score, &kit_world, KIT_CHANGES));
    CHECK_EQ_U64(test, score.landed, 1);
    CHECK_EQ_U64(test, score.sent_back, 1);
}

CTEST_SUITE("landscore",
            {"a_right_return_is_not_wrong_blame", t_a_right_return_is_not_wrong_blame},
            {"a_return_for_a_broken_main_is", t_a_return_for_a_broken_main_is},
            {"a_pair_red_only_together", t_a_pair_red_only_together},
            {"a_landing_that_breaks_main_is_wrong", t_a_landing_that_breaks_main_is_wrong},
            {"a_landing_on_a_check_that_is_red_already_is_not_wrong", t_a_landing_on_a_check_that_is_red_already_is_not_wrong},
            {"the_harmless_half_of_a_pair_is_wrong_when_it_lands_last", t_the_harmless_half_of_a_pair_is_wrong_when_it_lands_last},
            {"a_landing_that_makes_a_check_unsteady_is_counted_apart", t_a_landing_that_makes_a_check_unsteady_is_counted_apart},
            {"a_wrong_return_makes_the_wait_longer", t_a_wrong_return_makes_the_wait_longer},
            {"the_90th_of_100_of_ten_waits_is_the_ninth", t_the_90th_of_100_of_ten_waits_is_the_ninth},
            {"what_was_neither_landed_nor_sent_back", t_what_was_neither_landed_nor_sent_back},
            {"work_and_builds_for_each_landed_change", t_work_and_builds_for_each_landed_change},
            {"a_change_counts_once", t_a_change_counts_once})
