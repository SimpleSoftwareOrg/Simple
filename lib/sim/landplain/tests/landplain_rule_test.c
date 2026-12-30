#include "lib/sim/landplain/tests/landplain_kit.h"

enum { FIRST = 0, SECOND, THIRD };

static const landplain_rule one_by_one = {.batch_most = 1, .machine_slots = 1, .ends_s = KIT_ENDS_S};
static const landplain_rule batches = {.batch_most = LANDPLAIN_BATCH, .machine_slots = 1, .ends_s = KIT_ENDS_S};

static void t_three_good_changes(ctest_t *test) {
    kit_three_changes();
    CHECK(test, kit_run(&one_by_one));
    kit_check_fates(test, 3, 0, 0);
    kit_check_builds(test, 3, 60 + 20 + 10);
    kit_check_runs(test, 0, 0);
    kit_check_waits(test, 120 + 80, 120 + 80 + 70);
    CHECK(test, kit_run(&batches));
    kit_check_fates(test, 3, 0, 0);
    kit_check_builds(test, 1, 60);
    kit_check_runs(test, 0, 0);
    kit_check_waits(test, 120, 120);
    CHECK_EQ_U64(test, kit_world.move_count, 2);
}

static void t_the_middle_one_guilty_one_by_one(ctest_t *test) {
    kit_three_changes();
    kit_plan.changes[SECOND].effect = LANDWORLD_BREAKS;
    CHECK(test, kit_run(&one_by_one));
    kit_check_fates(test, 2, 1, 0);
    CHECK_EQ_U64(test, kit_score.fates[SECOND], LANDSCORE_SENT_BACK);
    kit_check_builds(test, 3, 60 + 20 + 10);
    kit_check_runs(test, 2, 20 + 20);
    kit_check_waits(test, 120, 120 + 80 + 2 * 80 + 70);
    CHECK_EQ_U64(test, kit_score.wrong_landings, 0);
}

static void t_the_middle_one_guilty_in_a_batch(ctest_t *test) {
    const uint32_t first_s = 120 + 2 * 80 + 90;
    kit_three_changes();
    kit_plan.changes[SECOND].effect = LANDWORLD_BREAKS;
    CHECK(test, kit_run(&batches));
    kit_check_fates(test, 2, 1, 0);
    CHECK_EQ_U64(test, kit_score.fates[SECOND], LANDSCORE_SENT_BACK);
    kit_check_builds(test, 5, 60 + 30 + 20 + 20 + 0);
    kit_check_runs(test, 6, 6 * 20);
    kit_check_waits(test, first_s, first_s + 2 * (80 + 2 * 80) + 60);
    CHECK_EQ_U64(test, kit_score.wrong_landings, 0);
}

static void t_reds_of_one_build_are_repeated_side_by_side(ctest_t *test) {
    const uint32_t split_s = 120 + 2 * (60 + 50);
    const uint32_t first_s = 120 + 2 * 90;
    const uint32_t second_s = 110 + 2 * 80 + 80 + 2 * 80;
    kit_three_changes();
    kit_plan.changes[FIRST].effect = LANDWORLD_BREAKS;
    kit_plan.changes[SECOND].effect = LANDWORLD_BREAKS;
    CHECK(test, kit_run(&batches));
    kit_check_fates(test, 1, 2, 0);
    kit_check_builds(test, 5, 60 + 60 + 50 + 20 + 0);
    kit_check_runs(test, 10, 2 * 50 + 2 * 30 + 4 * 20);
    kit_check_waits(test, split_s + first_s + second_s + 60, split_s + first_s + second_s + 60);
}

static void t_a_half_is_built_on_what_landed_before_it(ctest_t *test) {
    kit_three_changes();
    kit_plan.changes[THIRD] = (landworld_change){.edits = 5, .arrives_s = KIT_ARRIVES_S, .effect = LANDWORLD_BREAKS_WITH};
    kit_plan.changes[THIRD].partner = FIRST;
    CHECK(test, kit_run(&batches));
    kit_check_fates(test, 2, 1, 0);
    CHECK_EQ_U64(test, kit_score.fates[THIRD], LANDSCORE_SENT_BACK);
    CHECK_EQ_U64(test, kit_score.wrong_landings, 0);
}

static void t_the_order_is_that_of_arrival(ctest_t *test) {
    kit_three_changes();
    kit_plan.changes[FIRST].arrives_s = KIT_ARRIVES_S + 1;
    kit_plan.changes[THIRD].arrives_s = KIT_ARRIVES_S - 1;
    kit_plan.changes[SECOND].arrives_s = KIT_ARRIVES_S - 1;
    CHECK(test, kit_run(&one_by_one));
    CHECK_EQ_U64(test, kit_world.main[0], SECOND);
    CHECK_EQ_U64(test, kit_world.main[1], THIRD);
    CHECK_EQ_U64(test, kit_world.main[2], FIRST);
    CHECK_EQ_U64(test, kit_world.moves[1].at_s, KIT_ARRIVES_S - 1 + 120);
}

static void t_a_batch_holds_the_first_eight(ctest_t *test) {
    kit_three_changes();
    kit_plan.config.changes = LANDPLAIN_BATCH + 2;
    for (uint32_t change = 0; change < kit_plan.config.changes; change++) {
        kit_plan.changes[change] = (landworld_change){.edits = 1, .arrives_s = kit_plan.config.changes - change};
    }
    kit_plan.changes[LANDPLAIN_BATCH + 1].arrives_s = 0;
    for (uint32_t change = 0; change <= LANDPLAIN_BATCH; change++) kit_plan.changes[change].arrives_s += 1;
    CHECK(test, kit_run(&batches));
    CHECK_EQ_U64(test, kit_world.moves[1].change_count, 1);
    CHECK_EQ_U64(test, kit_world.moves[2].change_count, 1 + LANDPLAIN_BATCH);
    CHECK_EQ_U64(test, kit_world.main[1], LANDPLAIN_BATCH);
    CHECK_EQ_U64(test, kit_world.main[LANDPLAIN_BATCH], 1);
    CHECK_EQ_U64(test, kit_world.main[LANDPLAIN_BATCH + 1], 0);
}

static void t_a_build_with_a_change_that_left_is_for_nothing(ctest_t *test) {
    kit_three_changes();
    kit_plan.changes[SECOND].leaves_s = KIT_ARRIVES_S + 120;
    CHECK(test, kit_run(&batches));
    kit_check_fates(test, 2, 0, 0);
    CHECK_EQ_U64(test, kit_score.taken_back, 1);
    kit_check_builds(test, 2, 60 + 20);
    kit_check_runs(test, 0, 0);
    kit_check_waits(test, 120 + 80, 120 + 80);
    kit_plan.changes[SECOND].leaves_s++;
    CHECK(test, kit_run(&batches));
    kit_check_fates(test, 3, 0, 0);
}

static void t_a_half_with_a_change_that_left_is_not_built(ctest_t *test) {
    kit_three_changes();
    kit_plan.changes[FIRST].effect = LANDWORLD_BREAKS;
    kit_plan.changes[SECOND].leaves_s = KIT_ARRIVES_S + 120 + 2 * 90 + 1;
    CHECK(test, kit_run(&batches));
    kit_check_fates(test, 1, 1, 0);
    CHECK_EQ_U64(test, kit_score.taken_back, 1);
    CHECK_EQ_U64(test, kit_score.builds, 3);
}

static void t_a_build_on_an_old_main_is_for_nothing(ctest_t *test) {
    kit_three_changes();
    kit_plan.changes[THIRD].outside = true;
    kit_plan.changes[THIRD].arrives_s = KIT_ARRIVES_S + 1;
    CHECK(test, kit_run(&batches));
    kit_check_fates(test, 2, 0, 0);
    kit_check_builds(test, 2, 60 + 10);
    kit_check_runs(test, 0, 0);
    kit_check_waits(test, 120 + 70, 120 + 70);
}

static void t_what_has_no_answer_at_the_end_is_left_over(ctest_t *test) {
    landplain_rule rule = batches;
    kit_three_changes();
    rule.ends_s = KIT_ARRIVES_S + 120;
    CHECK(test, kit_run(&rule));
    kit_check_fates(test, 3, 0, 0);
    rule.ends_s--;
    CHECK(test, kit_run(&rule));
    kit_check_fates(test, 0, 0, 0);
    CHECK_EQ_U64(test, kit_score.left_over, 3);
    kit_plan.changes[SECOND].effect = LANDWORLD_BREAKS;
    rule = one_by_one;
    rule.ends_s = KIT_ARRIVES_S + 120 + 80 + 2 * 80 - 1;
    CHECK(test, kit_run(&rule));
    kit_check_fates(test, 1, 0, 0);
    CHECK_EQ_U64(test, kit_score.left_over, 2);
}

static void t_a_rule_that_lands_everything_lands_wrongly(ctest_t *test) {
    landplain_rule rule = batches;
    kit_three_changes();
    kit_plan.changes[SECOND].effect = LANDWORLD_BREAKS;
    CHECK(test, kit_run(&rule));
    CHECK_EQ_U64(test, kit_score.wrong_landings, 0);
    rule.judge = LANDPLAIN_LANDS_ALL;
    CHECK(test, kit_run(&rule));
    kit_check_fates(test, 3, 0, 0);
    CHECK_EQ_U64(test, kit_score.wrong_landings, 1);
}

static void t_a_rule_that_sends_everything_back_blames_wrongly(ctest_t *test) {
    landplain_rule rule = batches;
    kit_three_changes();
    kit_plan.changes[SECOND].effect = LANDWORLD_BREAKS;
    rule.judge = LANDPLAIN_RETURNS_ALL;
    CHECK(test, kit_run(&rule));
    kit_check_fates(test, 0, 3, 2);
}

static bool is_refused(landplain_rule rule) {
    static landplain_rule saved;
    saved = rule;
    return landworld_start(&kit_world, &kit_plan) && landworld_advance(&kit_world, 10) && !landplain_run(&kit_plain, &kit_world, &saved, &kit_score);
}

static void t_a_rule_out_of_bounds_is_refused(ctest_t *test) {
    kit_three_changes();
    CHECK(test, is_refused((landplain_rule){.batch_most = 0, .machine_slots = 1, .ends_s = 10}));
    CHECK(test, is_refused((landplain_rule){.batch_most = LANDPLAIN_BATCH + 1, .machine_slots = 1, .ends_s = 10}));
    CHECK(test, is_refused((landplain_rule){.batch_most = 1, .machine_slots = 0, .ends_s = 10}));
    CHECK(test, is_refused((landplain_rule){.batch_most = 1, .machine_slots = LANDPLAIN_SLOTS + 1, .ends_s = 10}));
    CHECK(test, is_refused((landplain_rule){.batch_most = 1, .machine_slots = 1, .ends_s = 9}));
    CHECK(test, !is_refused((landplain_rule){.batch_most = 1, .machine_slots = 1, .ends_s = 10}));
}

static void t_a_history_without_room_is_refused(ctest_t *test) {
    const landworld_stack nothing = {.count = 0};
    kit_three_changes();
    CHECK(test, landworld_start(&kit_world, &kit_plan));
    while (kit_world.move_count < LANDWORLD_MOVES - KIT_THREE + 1) CHECK(test, landworld_move_main(&kit_world, &nothing, 1) == LANDWORLD_OK);
    CHECK(test, !landplain_run(&kit_plain, &kit_world, &one_by_one, &kit_score));
    kit_world.move_count--;
    CHECK(test, landplain_run(&kit_plain, &kit_world, &one_by_one, &kit_score));
    kit_check_fates(test, 3, 0, 0);
}

CTEST_SUITE("landplain_rule",
            {"three_good_changes", t_three_good_changes},
            {"the_middle_one_guilty_one_by_one", t_the_middle_one_guilty_one_by_one},
            {"the_middle_one_guilty_in_a_batch", t_the_middle_one_guilty_in_a_batch},
            {"reds_of_one_build_are_repeated_side_by_side", t_reds_of_one_build_are_repeated_side_by_side},
            {"a_half_is_built_on_what_landed_before_it", t_a_half_is_built_on_what_landed_before_it},
            {"the_order_is_that_of_arrival", t_the_order_is_that_of_arrival},
            {"a_batch_holds_the_first_eight", t_a_batch_holds_the_first_eight},
            {"a_build_with_a_change_that_left_is_for_nothing", t_a_build_with_a_change_that_left_is_for_nothing},
            {"a_half_with_a_change_that_left_is_not_built", t_a_half_with_a_change_that_left_is_not_built},
            {"a_build_on_an_old_main_is_for_nothing", t_a_build_on_an_old_main_is_for_nothing},
            {"what_has_no_answer_at_the_end_is_left_over", t_what_has_no_answer_at_the_end_is_left_over},
            {"a_rule_that_lands_everything_lands_wrongly", t_a_rule_that_lands_everything_lands_wrongly},
            {"a_rule_that_sends_everything_back_blames_wrongly", t_a_rule_that_sends_everything_back_blames_wrongly},
            {"a_rule_out_of_bounds_is_refused", t_a_rule_out_of_bounds_is_refused},
            {"a_history_without_room_is_refused", t_a_history_without_room_is_refused})
