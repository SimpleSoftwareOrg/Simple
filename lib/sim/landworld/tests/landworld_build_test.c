#include "ctest/ctest.h"
#include "lib/sim/landworld/tests/landworld_kit.h"

enum { ALL_S = 91, LONG_S = 100, LONG_ALL_S = 161, SHARED_BY_TWO_S = 46 };

static const uint16_t first_two[] = {KIT_BOTTOM, KIT_ASIDE};
static landworld_answer answer;

static void check_cost(ctest_t *test, uint32_t work_s, uint32_t time_s) {
    CHECK_EQ_U64(test, answer.work_s, work_s);
    CHECK_EQ_U64(test, answer.time_s, KIT_FIXED_S + time_s);
    CHECK_EQ_U64(test, answer.required, KIT_CHECKS);
    CHECK_EQ_U64(test, answer.seen, KIT_CHECKS);
    CHECK_EQ_U64(test, answer.reds, 0);
}

static void t_nothing_cached_with_one_slot_and_with_several(ctest_t *test) {
    kit_plan_small();
    CHECK(test, kit_start_small());
    CHECK(test, landworld_kit_build(1, first_two, 1, &answer));
    check_cost(test, ALL_S, ALL_S);
    CHECK(test, landworld_kit_build(1, first_two, 2, &answer));
    check_cost(test, ALL_S, SHARED_BY_TWO_S);
    CHECK(test, landworld_kit_build(1, first_two, 8, &answer));
    check_cost(test, ALL_S, 30);
}

static void t_a_long_check_is_the_shortest_time(ctest_t *test) {
    kit_plan_small();
    kit_plan.checks[KIT_BOTTOM].run_s = LONG_S;
    CHECK(test, kit_start_small());
    CHECK(test, landworld_kit_build(0, first_two, 1, &answer));
    check_cost(test, LONG_ALL_S, LONG_ALL_S);
    CHECK(test, landworld_kit_build(0, first_two, 2, &answer));
    check_cost(test, LONG_ALL_S, LONG_S);
}

static void t_with_everything_cached_only_the_fixed_time_is_left(ctest_t *test) {
    kit_plan_small();
    CHECK(test, kit_start_small());
    CHECK(test, kit_build_and_keep(2, first_two, &answer));
    CHECK(test, landworld_kit_build(2, first_two, 1, &answer));
    check_cost(test, 0, 0);
}

static void t_a_result_is_not_known_before_its_build_ended(ctest_t *test) {
    kit_plan_small();
    CHECK(test, kit_start_small());
    CHECK(test, landworld_kit_build(2, first_two, 1, &answer));
    CHECK(test, landworld_kit_build(2, first_two, 1, &answer));
    check_cost(test, ALL_S, ALL_S);
}

static void t_content_that_did_not_change_is_not_built_again(ctest_t *test) {
    uint16_t stack[] = {KIT_ASIDE, KIT_MIDDLE, KIT_TOP};
    kit_plan_small();
    CHECK(test, kit_start_small());
    CHECK(test, kit_build_and_keep(1, stack, &answer));
    CHECK(test, kit_build_and_keep(2, stack, &answer));
    check_cost(test, 50, 50);
    const landworld_stack landing = kit_stack(1, stack);
    CHECK_EQ_I64(test, landworld_move_main(&kit_world, &landing, 1), LANDWORLD_OK);
    CHECK(test, landworld_kit_build(1, stack + 1, 1, &answer));
    check_cost(test, 0, 0);
    CHECK(test, landworld_kit_build(2, stack + 1, 1, &answer));
    check_cost(test, 20, 20);
}

static void t_the_17th_key_pushes_out_the_oldest(ctest_t *test) {
    kit_plan_small();
    for (uint32_t change = 0; change < KIT_CHANGES; change++) kit_plan.changes[change].edits = 1u << KIT_ASIDE;
    CHECK(test, kit_start_small());
    for (uint16_t change = 0; change < LANDWORLD_KEYS; change++) CHECK(test, kit_build_and_keep(1, &change, &answer));
    CHECK_EQ_U64(test, kit_world.lost_keys, 0);
    CHECK(test, landworld_kit_build(1, &(uint16_t){0}, 1, &answer));
    check_cost(test, 0, 0);
    CHECK(test, kit_build_and_keep(1, &(uint16_t){LANDWORLD_KEYS}, &answer));
    CHECK_EQ_U64(test, kit_world.lost_keys, 1);
    CHECK(test, landworld_kit_build(1, &(uint16_t){1}, 1, &answer));
    check_cost(test, 0, 0);
    CHECK(test, landworld_kit_build(1, &(uint16_t){0}, 1, &answer));
    check_cost(test, 11, 11);
}

static void t_the_same_answer_twice_is_kept_once(ctest_t *test) {
    kit_plan_small();
    CHECK(test, kit_start_small());
    CHECK(test, kit_build_and_keep(2, first_two, &answer));
    for (uint32_t again = 0; again < LANDWORLD_KEYS; again++) landworld_keep(&kit_world, &answer);
    CHECK_EQ_U64(test, kit_world.lost_keys, 0);
    CHECK_EQ_U64(test, kit_world.key_counts[KIT_TOP], 1);
}

static void t_a_run_of_one_check_leaves_the_cache_alone(ctest_t *test) {
    landworld_order order = {.stack = kit_stack(2, first_two), .slots = 3};
    kit_plan_small();
    CHECK(test, kit_start_small());
    for (uint32_t again = 0; again < 2; again++) {
        CHECK_EQ_I64(test, landworld_run(&kit_world, &order, KIT_TOP, &answer), LANDWORLD_OK);
        landworld_keep(&kit_world, &answer);
        CHECK_EQ_U64(test, answer.work_s, 20);
        CHECK_EQ_U64(test, answer.time_s, KIT_FIXED_S + 20);
        CHECK_EQ_U64(test, answer.required, 1);
        CHECK_EQ_U64(test, answer.seen, 1);
        CHECK(test, landworld_kit_build(2, first_two, 1, &answer));
        check_cost(test, again == 0 ? ALL_S : 0, again == 0 ? ALL_S : 0);
        landworld_keep(&kit_world, &answer);
    }
}

static void t_an_order_that_cannot_be_done_is_refused(ctest_t *test) {
    landworld_order order = {.slots = 0};
    kit_plan_small();
    CHECK(test, kit_start_small());
    CHECK_EQ_I64(test, landworld_build(&kit_world, &order, &answer), LANDWORLD_E_ORDER);
    order = (landworld_order){.slots = 1, .machine = 2};
    CHECK_EQ_I64(test, landworld_build(&kit_world, &order, &answer), LANDWORLD_E_ORDER);
    order.machine = 1;
    CHECK_EQ_I64(test, landworld_build(&kit_world, &order, &answer), LANDWORLD_OK);
    CHECK_EQ_I64(test, landworld_run(&kit_world, &order, KIT_CHECKS, &answer), LANDWORLD_E_ORDER);
    order.stack = kit_stack(2, (const uint16_t[]){1, 1});
    CHECK_EQ_I64(test, landworld_build(&kit_world, &order, &answer), LANDWORLD_E_STACK);
    CHECK_EQ_I64(test, landworld_run(&kit_world, &order, 0, &answer), LANDWORLD_E_STACK);
}

CTEST_SUITE("landworld_build",
            {"nothing_cached_with_one_slot_and_with_several", t_nothing_cached_with_one_slot_and_with_several},
            {"a_long_check_is_the_shortest_time", t_a_long_check_is_the_shortest_time},
            {"with_everything_cached_only_the_fixed_time_is_left", t_with_everything_cached_only_the_fixed_time_is_left},
            {"a_result_is_not_known_before_its_build_ended", t_a_result_is_not_known_before_its_build_ended},
            {"content_that_did_not_change_is_not_built_again", t_content_that_did_not_change_is_not_built_again},
            {"the_17th_key_pushes_out_the_oldest", t_the_17th_key_pushes_out_the_oldest},
            {"the_same_answer_twice_is_kept_once", t_the_same_answer_twice_is_kept_once},
            {"a_run_of_one_check_leaves_the_cache_alone", t_a_run_of_one_check_leaves_the_cache_alone},
            {"an_order_that_cannot_be_done_is_refused", t_an_order_that_cannot_be_done_is_refused})
