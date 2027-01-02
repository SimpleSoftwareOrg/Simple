#include "ctest/ctest.h"
#include "lib/sim/landsim/tests/landsim_kit.h"

enum { CHANGES = 30, HOUR_S = 3600, LONGEST_S = 900 };

static landsim_state g_again;
static landsim_state g_lost;

static bool invent(void) {
    landworld_config config = {.seed = 5, .packages = 8, .uses_most = 1, .checks = 64, .check_least_s = 5, .check_most_s = 60,
                               .changes = CHANGES, .changes_an_hour = 12, .machines = 6, .build_fixed_s = 30};
    config.faults = (landworld_faults){.breaks_permille = 150, .breaks_with_permille = 100, .unsteadies_permille = 60,
                                       .unsteady_checks_permille = 30, .unsteady_reds = 3, .unsteady_runs = 19,
                                       .taken_back_permille = 150, .taken_back_within_s = HOUR_S / 2, .main_breaks = 2,
                                       .main_breaks_at_s = HOUR_S, .main_mended_after_s = HOUR_S, .repair_of_nothing = true,
                                       .sick_one_in = 8, .machines = {LANDWORLD_SICK, LANDWORLD_FAILING, LANDWORLD_SILENT}};
    kit_small(1);
    kit_setup.machine_slots = 2;
    kit_setup.ends_s = 60 * HOUR_S;
    return landworld_invent(&kit_plan, &config);
}

static uint32_t times_sent_back(uint32_t change) {
    uint32_t times = 0;
    for (uint32_t index = landsim_kit_next(LANDLINE_LEFT, 0); index < kit_sim.records; index = landsim_kit_next(LANDLINE_LEFT, index + 1u)) {
        const landline_fact *fact = &kit_log[index].fact;
        if (fact->why == LANDLINE_SENT_BACK && fact->change == change) times++;
    }
    return times;
}

static void check_changes(ctest_t *test) {
    const uint32_t rows = kit_plan.config.changes + kit_plan.added;
    uint32_t outside = 0;
    for (uint32_t change = 0; change < rows; change++) {
        const landworld_change *row = &kit_plan.changes[change];
        const uint32_t ends = (kit_world.in_main[change] ? 1u : 0) + times_sent_back(change);
        outside += row->outside ? 1u : 0;
        if (row->leaves_s == 0) CHECK_EQ_U64(test, ends, 1);
        else CHECK(test, ends <= 1);
    }
    CHECK_EQ_U64(test, kit_score.landed + kit_score.sent_back + kit_score.taken_back, rows - outside);
    CHECK_EQ_U64(test, kit_score.left_over, 0);
    CHECK_EQ_U64(test, kit_score.wrong_landings + kit_score.wrongly_sent_back, 0);
    CHECK_EQ_U64(test, landsim_kit_count(LANDLINE_LANDED), kit_world.move_count - 1u - outside);
}

static void check_lost(ctest_t *test, uint32_t kept) {
    g_again = (landsim_state){.newest = 0};
    for (uint32_t index = 0; index < kept; index++) CHECK(test, landsim_fold(&g_again, &kit_log[index]));
    ctest_raw(&g_lost, sizeof g_lost);
    ctest_raw(&g_again, sizeof g_again);
    CHECK_EQ_MEM(test, &g_lost, sizeof g_lost, &g_again, sizeof g_again);
}

static void stop_everywhere(ctest_t *test, landsim_moment moment) {
    uint32_t records;
    CHECK(test, invent() && landsim_kit_run());
    check_changes(test);
    records = kit_sim.records;
    CHECK(test, landsim_kit_count(LANDLINE_HELD) > 0 && landsim_kit_count(LANDLINE_MAIN_RED) > 0 && kit_score.sent_back > 0 && kit_score.taken_back > 0);
    for (uint32_t record = 1; record <= records; record++) {
        kit_setup.stop = (landsim_stop){.record = record, .moment = moment, .lasts_s = record % 4u * (LONGEST_S / 3), .lost = &g_lost};
        CHECK(test, landsim_kit_run());
        CHECK_EQ_U64(test, kit_sim.stops, 1);
        check_changes(test);
        check_lost(test, moment == LANDSIM_BEFORE_THE_RECORD ? record - 1u : record);
    }
}

static void t_a_stop_at_every_place_before_the_record(ctest_t *test) {
    stop_everywhere(test, LANDSIM_BEFORE_THE_RECORD);
}

static void t_a_stop_at_every_place_before_the_action(ctest_t *test) {
    stop_everywhere(test, LANDSIM_BEFORE_THE_ACTION);
}

static void t_a_stop_at_every_place_after_the_action(ctest_t *test) {
    stop_everywhere(test, LANDSIM_AFTER_THE_ACTION);
}

CTEST_SUITE("landsim_every_place",
            {"a_stop_at_every_place_before_the_record", t_a_stop_at_every_place_before_the_record},
            {"a_stop_at_every_place_before_the_action", t_a_stop_at_every_place_before_the_action},
            {"a_stop_at_every_place_after_the_action", t_a_stop_at_every_place_after_the_action})
