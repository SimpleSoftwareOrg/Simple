#include "ctest/ctest.h"
#include "lib/sim/landworld/tests/landworld_kit.h"

static const landworld_stack nothing = {.count = 0};

static uint64_t key_with(uint16_t change, uint32_t check) {
    const landworld_stack stack = kit_stack(1, &change);
    return landworld_key(&kit_world, &stack, check);
}

static bool touches(uint16_t change, uint32_t check) {
    return key_with(change, check) != landworld_key(&kit_world, &nothing, check);
}

static void t_a_change_touches_what_depends_on_it(ctest_t *test) {
    static const uint32_t first_touched[KIT_CHECKS] = {KIT_BOTTOM, KIT_MIDDLE, KIT_TOP, KIT_ASIDE};
    static const uint32_t last_touched[KIT_CHECKS] = {KIT_TOP, KIT_TOP, KIT_TOP, KIT_ASIDE};
    kit_plan_small();
    CHECK(test, kit_start_small());
    for (uint16_t change = 0; change < KIT_CHECKS; change++) {
        for (uint32_t check = 0; check < KIT_CHECKS; check++) {
            CHECK_EQ_U64(test, touches(change, check), check >= first_touched[change] && check <= last_touched[change]);
        }
    }
}

static void t_a_landing_changes_no_key(ctest_t *test) {
    const landworld_stack both = kit_stack(2, (const uint16_t[]){KIT_MIDDLE, KIT_BOTTOM});
    const landworld_stack first = kit_stack(1, both.changes);
    uint64_t before;
    uint64_t alone;
    kit_plan_small();
    CHECK(test, kit_start_small());
    before = landworld_key(&kit_world, &both, KIT_TOP);
    alone = key_with(KIT_BOTTOM, KIT_TOP);
    CHECK_EQ_I64(test, landworld_move_main(&kit_world, &first, 1), LANDWORLD_OK);
    CHECK_EQ_U64(test, key_with(KIT_BOTTOM, KIT_TOP), before);
    CHECK(test, before != alone);
}

static void t_the_open_changes_are_those_that_came_and_did_not_land(ctest_t *test) {
    const landworld_stack second = kit_stack(1, (const uint16_t[]){1});
    uint16_t open[KIT_CHANGES] = {0};
    kit_plan_small();
    CHECK(test, landworld_start(&kit_world, &kit_plan));
    CHECK(test, landworld_advance(&kit_world, 9));
    CHECK_EQ_U64(test, landworld_open(&kit_world, open, KIT_CHANGES), 0);
    CHECK(test, landworld_advance(&kit_world, 30));
    CHECK_EQ_U64(test, landworld_open(&kit_world, open, KIT_CHANGES), 3);
    CHECK_EQ_U64(test, landworld_open(&kit_world, open, KIT_CHANGES), 3);
    CHECK_EQ_I64(test, landworld_move_main(&kit_world, &second, 1), LANDWORLD_OK);
    CHECK_EQ_U64(test, landworld_open(&kit_world, open, KIT_CHANGES), 2);
    CHECK_EQ_U64(test, open[0], 0);
    CHECK_EQ_U64(test, open[1], 2);
    CHECK(test, !landworld_advance(&kit_world, 29));
}

static void t_a_list_that_is_too_short_says_how_many_there_are(ctest_t *test) {
    uint16_t open[3] = {99, 99, 99};
    kit_plan_small();
    CHECK(test, kit_start_small());
    CHECK_EQ_U64(test, landworld_open(&kit_world, open, 2), KIT_CHANGES);
    CHECK_EQ_U64(test, open[1], 1);
    CHECK_EQ_U64(test, open[2], 99);
}

static void t_the_history_names_each_digest_and_its_changes(ctest_t *test) {
    const landworld_stack stack = kit_stack(3, (const uint16_t[]){4, 0, 9});
    kit_plan_small();
    CHECK(test, kit_start_small());
    CHECK_EQ_U64(test, kit_world.move_count, 1);
    CHECK_EQ_I64(test, landworld_move_main(&kit_world, &stack, 77), LANDWORLD_OK);
    CHECK_EQ_U64(test, kit_world.move_count, 2);
    CHECK_EQ_U64(test, kit_world.moves[1].digest, 77);
    CHECK_EQ_U64(test, kit_world.moves[1].at_s, KIT_LATEST_S);
    CHECK_EQ_U64(test, kit_world.moves[1].change_count, 3);
    CHECK_EQ_MEM(test, kit_world.main, 3 * sizeof(uint16_t), stack.changes, 3 * sizeof(uint16_t));
}

static void t_a_full_history_is_reported(ctest_t *test) {
    const landworld_stack one = kit_stack(1, (const uint16_t[]){0});
    kit_plan_small();
    CHECK(test, kit_start_small());
    while (kit_world.move_count < LANDWORLD_MOVES) CHECK_EQ_I64(test, landworld_move_main(&kit_world, &nothing, 5), LANDWORLD_OK);
    CHECK_EQ_I64(test, landworld_move_main(&kit_world, &one, 5), LANDWORLD_E_FULL);
    CHECK_EQ_U64(test, kit_world.main_count, 0);
    CHECK_EQ_U64(test, landworld_open(&kit_world, NULL, 0), KIT_CHANGES);
}

static void t_a_stack_holds_open_changes_once(ctest_t *test) {
    landworld_stack stack = kit_stack(1, (const uint16_t[]){3});
    kit_plan_small();
    CHECK(test, landworld_start(&kit_world, &kit_plan) && landworld_advance(&kit_world, 39));
    CHECK(test, !landworld_is_stack(&kit_world, &stack));
    CHECK(test, landworld_advance(&kit_world, 40));
    CHECK(test, landworld_is_stack(&kit_world, &stack));
    CHECK_EQ_I64(test, landworld_move_main(&kit_world, &stack, 1), LANDWORLD_OK);
    CHECK_EQ_I64(test, landworld_move_main(&kit_world, &stack, 1), LANDWORLD_E_STACK);
    CHECK_EQ_U64(test, kit_world.main_count, 1);
    stack = kit_stack(3, (const uint16_t[]){0, 1, 0});
    CHECK(test, !landworld_is_stack(&kit_world, &stack));
    stack.changes[2] = KIT_CHANGES;
    CHECK(test, !landworld_is_stack(&kit_world, &stack));
    stack.count = LANDWORLD_STACK + 1;
    CHECK(test, !landworld_is_stack(&kit_world, &stack));
}

static void t_a_plan_that_fits_no_world_is_refused(ctest_t *test) {
    kit_plan_small();
    kit_plan.uses[KIT_BOTTOM] = 1u << KIT_BOTTOM;
    CHECK(test, !kit_start_small());
    kit_plan_small();
    kit_plan.checks[0].package = KIT_CHECKS;
    CHECK(test, !kit_start_small());
    kit_plan_small();
    kit_plan.changes[0].edits = 1u << KIT_CHECKS;
    CHECK(test, !kit_start_small());
    kit_plan_small();
    kit_plan.config.changes = LANDWORLD_CHANGES + 1;
    CHECK(test, !kit_start_small());
    CHECK(test, !landworld_invent(&kit_plan, &(landworld_config){.packages = 1, .machines = 1}));
}

CTEST_SUITE("landworld_main",
            {"a_change_touches_what_depends_on_it", t_a_change_touches_what_depends_on_it},
            {"a_landing_changes_no_key", t_a_landing_changes_no_key},
            {"the_open_changes_are_those_that_came_and_did_not_land", t_the_open_changes_are_those_that_came_and_did_not_land},
            {"a_list_that_is_too_short_says_how_many_there_are", t_a_list_that_is_too_short_says_how_many_there_are},
            {"the_history_names_each_digest_and_its_changes", t_the_history_names_each_digest_and_its_changes},
            {"a_full_history_is_reported", t_a_full_history_is_reported},
            {"a_stack_holds_open_changes_once", t_a_stack_holds_open_changes_once},
            {"a_plan_that_fits_no_world_is_refused", t_a_plan_that_fits_no_world_is_refused})
