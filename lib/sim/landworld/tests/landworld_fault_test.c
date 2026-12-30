#include "ctest/ctest.h"
#include "lib/sim/landworld/tests/landworld_kit.h"

enum { RUNS = 10000, FEWEST_REDS = 1400, MOST_REDS = 1800 };

static const uint16_t both[] = {KIT_BOTTOM, KIT_MIDDLE};
static landworld_answer answer;

static void plant(uint32_t change, landworld_effect effect, uint16_t check, uint16_t partner) {
    kit_plan.changes[change].effect = effect;
    kit_plan.changes[change].check = check;
    kit_plan.changes[change].partner = partner;
}

static bool is_red(uint32_t count, const uint16_t *changes, uint32_t check) {
    const landworld_stack stack = kit_stack(count, changes);
    return landworld_red(&kit_world, &stack, check);
}

static uint32_t reds_of(uint32_t runs, uint16_t change, uint32_t check) {
    const landworld_order order = {.stack = kit_stack(1, &change), .slots = 1};
    uint32_t reds = 0;
    for (uint32_t run = 0; run < runs; run++) {
        if (landworld_run(&kit_world, &order, check, &answer) != LANDWORLD_OK) return 0;
        reds += answer.reds;
    }
    return reds;
}

static void t_a_change_makes_a_check_red(ctest_t *test) {
    kit_plan_small();
    CHECK(test, kit_start_small());
    CHECK(test, !is_red(1, both, KIT_TOP));
    plant(KIT_BOTTOM, LANDWORLD_BREAKS, KIT_TOP, 0);
    CHECK(test, kit_start_small());
    CHECK(test, is_red(1, both, KIT_TOP) && is_red(2, both, KIT_TOP));
    CHECK(test, !is_red(0, both, KIT_TOP) && !is_red(1, both + 1, KIT_TOP) && !is_red(1, both, KIT_MIDDLE));
}

static void t_a_red_result_is_never_kept(ctest_t *test) {
    kit_plan_small();
    CHECK(test, kit_start_small() && landworld_kit_build(1, both, 1, &answer));
    CHECK_EQ_U64(test, answer.reds, 0);
    plant(KIT_BOTTOM, LANDWORLD_BREAKS, KIT_TOP, 0);
    CHECK(test, kit_start_small());
    for (uint32_t again = 0; again < 2; again++) {
        CHECK(test, kit_build_and_keep(1, both, &answer));
        CHECK_EQ_U64(test, answer.reds, 1);
        CHECK_EQ_U64(test, answer.red[0], KIT_TOP);
        CHECK_EQ_U64(test, answer.seen, KIT_CHECKS);
        CHECK_EQ_U64(test, answer.work_s, again == 0 ? 91 : 20);
    }
}

static void t_two_changes_are_red_only_together(ctest_t *test) {
    const landworld_stack first = kit_stack(1, both);
    kit_plan_small();
    CHECK(test, kit_start_small() && !is_red(2, both, KIT_MIDDLE));
    plant(KIT_MIDDLE, LANDWORLD_BREAKS_WITH, KIT_MIDDLE, KIT_BOTTOM);
    CHECK(test, kit_start_small());
    CHECK(test, !is_red(1, both, KIT_MIDDLE) && !is_red(1, both + 1, KIT_MIDDLE));
    CHECK(test, is_red(2, both, KIT_MIDDLE));
    CHECK(test, is_red(2, (const uint16_t[]){KIT_MIDDLE, KIT_BOTTOM}, KIT_MIDDLE));
    CHECK_EQ_I64(test, landworld_move_main(&kit_world, &first, 1), LANDWORLD_OK);
    CHECK(test, !is_red(0, both, KIT_MIDDLE) && is_red(1, both + 1, KIT_MIDDLE));
}

static void t_a_check_is_red_in_3_of_19_runs(ctest_t *test) {
    kit_plan_small();
    kit_plan.config.faults.unsteady_reds = 3;
    kit_plan.config.faults.unsteady_runs = 19;
    CHECK(test, kit_start_small());
    CHECK_EQ_U64(test, reds_of(RUNS, KIT_BOTTOM, KIT_TOP), 0);
    kit_plan.checks[KIT_TOP].unsteady = true;
    CHECK(test, kit_start_small());
    uint32_t reds = reds_of(RUNS, KIT_BOTTOM, KIT_TOP);
    CHECK(test, reds >= FEWEST_REDS && reds <= MOST_REDS);
    CHECK_EQ_U64(test, reds_of(RUNS, KIT_BOTTOM, KIT_MIDDLE), 0);
    CHECK(test, !is_red(1, both, KIT_TOP));
}

static void t_a_change_makes_a_check_red_now_and_then(ctest_t *test) {
    kit_plan_small();
    kit_plan.config.faults.unsteady_reds = 7;
    kit_plan.config.faults.unsteady_runs = 11;
    plant(KIT_MIDDLE, LANDWORLD_UNSTEADIES, KIT_TOP, 0);
    CHECK(test, kit_start_small());
    CHECK_EQ_U64(test, reds_of(RUNS, KIT_BOTTOM, KIT_TOP), 0);
    uint32_t reds = reds_of(RUNS, KIT_MIDDLE, KIT_TOP);
    CHECK(test, reds >= 6200 && reds <= 6530);
    CHECK(test, !is_red(1, both + 1, KIT_TOP));
}

static void t_a_sick_machine_is_red_for_some_checks(ctest_t *test) {
    landworld_order order = {.stack = kit_stack(1, both), .slots = 1, .machine = 1};
    kit_plan_small();
    kit_plan.config.faults.sick_one_in = 2;
    CHECK(test, kit_start_small());
    CHECK(test, landworld_build(&kit_world, &order, &answer) == LANDWORLD_OK && answer.reds == 0);
    kit_plan.config.faults.machines[1] = LANDWORLD_SICK;
    CHECK(test, kit_start_small());
    CHECK(test, landworld_build(&kit_world, &order, &answer) == LANDWORLD_OK);
    landworld_keep(&kit_world, &answer);
    CHECK_EQ_U64(test, answer.reds, 2);
    CHECK_EQ_U64(test, answer.red[0], KIT_BOTTOM);
    CHECK_EQ_U64(test, answer.red[1], KIT_TOP);
    CHECK(test, !is_red(1, both, KIT_TOP));
    CHECK(test, landworld_kit_build(1, both, 1, &answer));
    CHECK_EQ_U64(test, answer.reds, 0);
    CHECK_EQ_U64(test, answer.work_s, 50);
}

static void check_machine(ctest_t *test, landworld_health health, landworld_end end) {
    landworld_order order = {.stack = kit_stack(1, both), .slots = 1, .machine = 1};
    kit_plan_small();
    kit_plan.config.faults.machines[1] = health;
    CHECK(test, kit_start_small());
    CHECK_EQ_I64(test, landworld_build(&kit_world, &order, &answer), LANDWORLD_OK);
    CHECK_EQ_I64(test, answer.end, end);
    CHECK_EQ_U64(test, answer.required, KIT_CHECKS);
    CHECK_EQ_U64(test, answer.seen, 0);
    CHECK_EQ_U64(test, answer.time_s, 0);
    CHECK_EQ_I64(test, landworld_run(&kit_world, &order, 0, &answer), LANDWORLD_OK);
    CHECK_EQ_I64(test, answer.end, end);
    CHECK_EQ_U64(test, answer.reds, 0);
    CHECK(test, landworld_kit_build(1, both, 1, &answer));
    CHECK_EQ_I64(test, answer.end, LANDWORLD_DONE);
    CHECK_EQ_U64(test, answer.work_s, 91);
}

static void t_a_machine_fails_at_once(ctest_t *test) {
    check_machine(test, LANDWORLD_FAILING, LANDWORLD_MACHINE_FAILED);
}

static void t_a_machine_never_answers(ctest_t *test) {
    check_machine(test, LANDWORLD_SILENT, LANDWORLD_NO_END);
}

static void t_an_author_takes_a_change_back(ctest_t *test) {
    kit_plan_small();
    CHECK(test, kit_start_small());
    CHECK_EQ_U64(test, landworld_open(&kit_world, NULL, 0), KIT_CHANGES);
    kit_plan.changes[4].leaves_s = KIT_LATEST_S + 5;
    CHECK(test, kit_start_small() && landworld_advance(&kit_world, KIT_LATEST_S + 4));
    CHECK_EQ_U64(test, landworld_open(&kit_world, NULL, 0), KIT_CHANGES);
    CHECK(test, landworld_advance(&kit_world, KIT_LATEST_S + 5));
    CHECK_EQ_U64(test, landworld_open(&kit_world, NULL, 0), KIT_CHANGES - 1);
    CHECK(test, !landworld_send_back(&kit_world, 4));
}

static void t_a_change_that_is_sent_back_is_closed(ctest_t *test) {
    uint16_t open[KIT_CHANGES] = {99};
    kit_plan_small();
    CHECK(test, kit_start_small());
    CHECK(test, landworld_send_back(&kit_world, 0));
    CHECK(test, !landworld_send_back(&kit_world, 0) && !landworld_send_back(&kit_world, KIT_CHANGES));
    CHECK_EQ_U64(test, landworld_open(&kit_world, open, KIT_CHANGES), KIT_CHANGES - 1);
    CHECK_EQ_U64(test, open[0], 1);
}

CTEST_SUITE("landworld_fault",
            {"a_change_makes_a_check_red", t_a_change_makes_a_check_red},
            {"a_red_result_is_never_kept", t_a_red_result_is_never_kept},
            {"two_changes_are_red_only_together", t_two_changes_are_red_only_together},
            {"a_check_is_red_in_3_of_19_runs", t_a_check_is_red_in_3_of_19_runs},
            {"a_change_makes_a_check_red_now_and_then", t_a_change_makes_a_check_red_now_and_then},
            {"a_sick_machine_is_red_for_some_checks", t_a_sick_machine_is_red_for_some_checks},
            {"a_machine_fails_at_once", t_a_machine_fails_at_once},
            {"a_machine_never_answers", t_a_machine_never_answers},
            {"an_author_takes_a_change_back", t_an_author_takes_a_change_back},
            {"a_change_that_is_sent_back_is_closed", t_a_change_that_is_sent_back_is_closed})
