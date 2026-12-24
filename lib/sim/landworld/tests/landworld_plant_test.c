#include "ctest/ctest.h"
#include "lib/sim/landworld/tests/landworld_kit.h"

enum { BREAKS_AT_S = 5000, MENDED_S = 6000, HALF_WAY_S = 5500, CHANGES = 400 };

static const landworld_config calm = {.seed = 11, .packages = 40, .uses_most = 2, .checks = 300, .check_least_s = 5,
                                      .check_most_s = 90, .changes = CHANGES, .changes_an_hour = 10, .machines = 4,
                                      .build_fixed_s = 30};
static const landworld_stack nothing = {.count = 0};
static landworld_plan other_plan;
static landworld_answer answer;

static bool start(landworld_plan *plan, const landworld_config *config, uint32_t now_s) {
    return landworld_invent(plan, config) && landworld_start(&kit_world, plan) && landworld_advance(&kit_world, now_s);
}

static uint32_t reds_with(const landworld_stack *stack) {
    uint32_t reds = 0;
    for (uint32_t check = 0; check < kit_plan.config.checks; check++) reds += landworld_red(&kit_world, stack, check) ? 1u : 0u;
    return reds;
}

static landworld_config broken_main(uint32_t breaks) {
    landworld_config config = calm;
    config.changes = 0;
    config.faults.main_breaks = breaks;
    config.faults.main_breaks_at_s = BREAKS_AT_S;
    config.faults.main_mended_after_s = MENDED_S - BREAKS_AT_S;
    return config;
}

static void t_main_is_broken_from_outside(ctest_t *test) {
    const landworld_config config = broken_main(2);
    CHECK(test, start(&kit_plan, &calm, MENDED_S) && reds_with(&nothing) == 0);
    CHECK_EQ_U64(test, kit_world.move_count, 1);
    CHECK(test, start(&kit_plan, &config, BREAKS_AT_S - 1) && reds_with(&nothing) == 0);
    uint64_t key = landworld_key(&kit_world, &nothing, kit_plan.changes[0].check);
    CHECK(test, landworld_advance(&kit_world, MENDED_S - 1));
    CHECK_EQ_U64(test, reds_with(&nothing), 2);
    CHECK(test, landworld_key(&kit_world, &nothing, kit_plan.changes[0].check) != key);
    CHECK_EQ_U64(test, kit_world.move_count, 3);
    CHECK_EQ_U64(test, kit_world.moves[2].at_s, BREAKS_AT_S);
    CHECK(test, kit_world.moves[2].digest != kit_world.moves[1].digest);
}

static void t_each_repair_mends_one_check(ctest_t *test) {
    const landworld_config config = broken_main(2);
    landworld_stack repairs = {.count = 1};
    CHECK(test, start(&kit_plan, &config, MENDED_S - 1));
    CHECK_EQ_U64(test, landworld_open(&kit_world, repairs.changes, 2), 0);
    CHECK(test, landworld_advance(&kit_world, MENDED_S));
    CHECK_EQ_U64(test, landworld_open(&kit_world, repairs.changes, 2), 2);
    CHECK(test, kit_plan.changes[repairs.changes[0]].repair && kit_plan.changes[repairs.changes[1]].repair);
    CHECK_EQ_U64(test, reds_with(&repairs), 1);
    repairs.count = 2;
    CHECK_EQ_U64(test, reds_with(&repairs), 0);
    CHECK_EQ_I64(test, landworld_move_main(&kit_world, &repairs, 1), LANDWORLD_OK);
    CHECK_EQ_U64(test, reds_with(&nothing), 0);
}

static void t_main_is_mended_from_outside(ctest_t *test) {
    landworld_config config = broken_main(1);
    config.faults.main_mended_outside = true;
    CHECK(test, start(&kit_plan, &config, MENDED_S - 1));
    CHECK_EQ_U64(test, reds_with(&nothing), 1);
    CHECK(test, landworld_advance(&kit_world, MENDED_S));
    CHECK_EQ_U64(test, reds_with(&nothing), 0);
    CHECK_EQ_U64(test, kit_world.move_count, 3);
    CHECK_EQ_U64(test, landworld_open(&kit_world, NULL, 0), 0);
    CHECK(test, !landworld_is_stack(&kit_world, &(landworld_stack){.changes = {1}, .count = 1}));
}

static void t_a_repair_mends_nothing(ctest_t *test) {
    landworld_config config = broken_main(1);
    landworld_stack repair = {.count = 1};
    CHECK(test, start(&kit_plan, &config, HALF_WAY_S));
    CHECK_EQ_U64(test, landworld_open(&kit_world, repair.changes, 1), 0);
    config.faults.repair_of_nothing = true;
    CHECK(test, start(&kit_plan, &config, HALF_WAY_S - 1) && landworld_open(&kit_world, repair.changes, 1) == 0);
    CHECK(test, landworld_advance(&kit_world, HALF_WAY_S));
    CHECK_EQ_U64(test, landworld_open(&kit_world, repair.changes, 1), 1);
    CHECK(test, kit_plan.changes[repair.changes[0]].repair);
    CHECK_EQ_U64(test, reds_with(&repair), 1);
    CHECK(test, landworld_advance(&kit_world, MENDED_S));
    CHECK_EQ_U64(test, landworld_open(&kit_world, NULL, 0), 2);
}

static void t_a_move_from_outside_reports_a_full_history(ctest_t *test) {
    const landworld_config config = broken_main(1);
    CHECK(test, start(&kit_plan, &config, 0));
    while (kit_world.move_count < LANDWORLD_MOVES) CHECK_EQ_I64(test, landworld_move_main(&kit_world, &nothing, 5), LANDWORLD_OK);
    CHECK(test, landworld_advance(&kit_world, BREAKS_AT_S - 1));
    CHECK(test, !landworld_advance(&kit_world, BREAKS_AT_S));
    CHECK_EQ_U64(test, kit_world.now_s, BREAKS_AT_S - 1);
}

static landworld_config stormy(void) {
    landworld_config config = broken_main(2);
    config.changes = CHANGES;
    config.faults.breaks_permille = 200;
    config.faults.breaks_with_permille = 100;
    config.faults.unsteadies_permille = 50;
    config.faults.unsteady_checks_permille = 30;
    config.faults.unsteady_reds = 3;
    config.faults.unsteady_runs = 19;
    config.faults.taken_back_permille = 80;
    config.faults.taken_back_within_s = 7200;
    return config;
}

static uint32_t other_checks(void) {
    uint32_t different = 0;
    for (uint32_t check = 0; check < calm.checks; check++) {
        if (kit_plan.checks[check].package != other_plan.checks[check].package) different++;
        if (kit_plan.checks[check].run_s != other_plan.checks[check].run_s) different++;
    }
    return different;
}

static void t_other_faults_leave_graph_and_arrivals_alone(ctest_t *test) {
    const landworld_config config = stormy();
    uint32_t different = 0;
    CHECK(test, landworld_invent(&kit_plan, &calm) && landworld_invent(&other_plan, &config));
    CHECK_EQ_MEM(test, kit_plan.uses, sizeof kit_plan.uses, other_plan.uses, sizeof other_plan.uses);
    CHECK_EQ_U64(test, other_checks(), 0);
    for (uint32_t change = 0; change < CHANGES; change++) {
        if (kit_plan.changes[change].edits != other_plan.changes[change].edits) different++;
        if (kit_plan.changes[change].arrives_s != other_plan.changes[change].arrives_s) different++;
        if (kit_plan.changes[change].effect != LANDWORLD_HARMLESS || kit_plan.changes[change].leaves_s != 0) different++;
    }
    CHECK_EQ_U64(test, different, 0);
}

static void check_between(ctest_t *test, uint32_t count, uint32_t least, uint32_t most) {
    CHECK(test, count >= least);
    CHECK(test, count <= most);
}

static void t_the_shares_are_about_those_asked_for(ctest_t *test) {
    const landworld_config config = stormy();
    uint32_t effects[LANDWORLD_BREAKS_UNTIL + 1] = {0};
    uint32_t taken_back = 0;
    uint32_t unsteady = 0;
    CHECK(test, start(&kit_plan, &config, 0));
    for (uint32_t change = 0; change < CHANGES; change++) {
        effects[kit_plan.changes[change].effect]++;
        if (kit_plan.changes[change].leaves_s > kit_plan.changes[change].arrives_s) taken_back++;
    }
    for (uint32_t check = 0; check < config.checks; check++) unsteady += kit_plan.checks[check].unsteady ? 1u : 0u;
    check_between(test, effects[LANDWORLD_BREAKS], 55, 105);
    check_between(test, effects[LANDWORLD_BREAKS_WITH], 20, 60);
    check_between(test, effects[LANDWORLD_UNSTEADIES], 8, 35);
    check_between(test, taken_back, 16, 50);
    check_between(test, unsteady, 2, 20);
    CHECK_EQ_U64(test, landworld_guilty_permille(&kit_world), (effects[LANDWORLD_BREAKS] + effects[LANDWORLD_BREAKS_WITH]) * 1000 / CHANGES);
}

static void t_only_the_first_16_reds_are_named(ctest_t *test) {
    landworld_config config = calm;
    const landworld_order order = {.slots = 1};
    config.faults.machines[0] = LANDWORLD_SICK;
    config.faults.sick_one_in = 10;
    CHECK(test, start(&kit_plan, &config, 0));
    CHECK_EQ_I64(test, landworld_build(&kit_world, &order, &answer), LANDWORLD_OK);
    CHECK_EQ_U64(test, answer.reds, 30);
    CHECK_EQ_U64(test, answer.red[LANDWORLD_REDS - 1], 150);
}

static void t_a_fault_that_fits_no_world_is_refused(ctest_t *test) {
    landworld_config config = calm;
    config.faults.breaks_permille = 600;
    config.faults.unsteadies_permille = 401;
    CHECK(test, !landworld_invent(&kit_plan, &config));
    config = broken_main(LANDWORLD_MAIN_BREAKS + 1);
    CHECK(test, !landworld_invent(&kit_plan, &config));
    config = calm;
    config.faults.repair_of_nothing = true;
    CHECK(test, !landworld_invent(&kit_plan, &config));
    kit_plan_small();
    kit_plan.changes[KIT_ASIDE].effect = LANDWORLD_BREAKS;
    kit_plan.changes[KIT_ASIDE].check = KIT_TOP;
    CHECK(test, !kit_start_small());
    kit_plan.changes[KIT_ASIDE].check = KIT_ASIDE;
    CHECK(test, kit_start_small());
    kit_plan.changes[KIT_ASIDE].partner = LANDWORLD_ROWS;
    CHECK(test, !kit_start_small());
}

CTEST_SUITE("landworld_plant",
            {"main_is_broken_from_outside", t_main_is_broken_from_outside},
            {"each_repair_mends_one_check", t_each_repair_mends_one_check},
            {"main_is_mended_from_outside", t_main_is_mended_from_outside},
            {"a_repair_mends_nothing", t_a_repair_mends_nothing},
            {"a_move_from_outside_reports_a_full_history", t_a_move_from_outside_reports_a_full_history},
            {"other_faults_leave_graph_and_arrivals_alone", t_other_faults_leave_graph_and_arrivals_alone},
            {"the_shares_are_about_those_asked_for", t_the_shares_are_about_those_asked_for},
            {"only_the_first_16_reds_are_named", t_only_the_first_16_reds_are_named},
            {"a_fault_that_fits_no_world_is_refused", t_a_fault_that_fits_no_world_is_refused})
