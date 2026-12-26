#include "lib/sim/landplain/tests/landplain_kit.h"

enum { WORLDS = 100, SICK_WORLDS = 20, DAY_S = 86400 };

static landworld_config config_of(uint64_t seed) {
    landworld_config config = {.seed = seed, .packages = 16, .uses_most = 1, .checks = 64, .check_least_s = 5, .check_most_s = 60,
                               .changes = 60, .changes_an_hour = 12, .machines = 4, .build_fixed_s = 30};
    config.faults = (landworld_faults){.breaks_permille = 150, .breaks_with_permille = 50, .unsteadies_permille = 20,
                                       .unsteady_checks_permille = 30, .unsteady_reds = 3, .unsteady_runs = 19,
                                       .taken_back_permille = 60, .taken_back_within_s = 3600, .main_breaks = seed % 3u,
                                       .main_breaks_at_s = 7200, .main_mended_after_s = 3600, .sick_one_in = 9};
    config.faults.main_mended_outside = seed % 2u == 0;
    config.faults.repair_of_nothing = seed % 3u == 2;
    config.faults.machines[seed % 4u] = (landworld_health)(seed / 4u % 4u);
    return config;
}

static bool run_world(uint64_t seed, uint32_t batch_most, bool repeats_elsewhere) {
    const landworld_config config = config_of(seed);
    landplain_rule rule = {.batch_most = batch_most, .machine_slots = 2, .repeats_elsewhere = repeats_elsewhere};
    rule.ends_s = seed % 5u == 0 ? DAY_S / 8 : DAY_S;
    return landworld_invent(&kit_plan, &config) && kit_run(&rule);
}

static void check_world(ctest_t *test, uint32_t *taken_back, uint32_t *left_over) {
    uint32_t arrived;
    CHECK_EQ_U64(test, kit_wrong_fates(&arrived), 0);
    CHECK_EQ_U64(test, kit_score.landed + kit_score.sent_back + kit_score.taken_back + kit_score.left_over, arrived);
    CHECK(test, kit_score.landed > 0 && kit_score.sent_back > 0);
    *taken_back += kit_score.taken_back;
    *left_over += kit_score.left_over;
}

static void t_every_change_has_exactly_one_fate(ctest_t *test) {
    uint32_t taken_back = 0;
    uint32_t left_over = 0;
    for (uint64_t seed = 1; seed <= WORLDS; seed++) {
        CHECK(test, run_world(seed, 1, seed % 2u == 0));
        check_world(test, &taken_back, &left_over);
        CHECK(test, run_world(seed, LANDPLAIN_BATCH, seed % 2u == 0));
        check_world(test, &taken_back, &left_over);
    }
    CHECK(test, taken_back > 0 && left_over > 0);
}

static uint32_t wrong_blame(ctest_t *test, uint32_t batch_most, bool repeats_elsewhere) {
    const landplain_rule rule = {.batch_most = batch_most, .machine_slots = 2, .ends_s = DAY_S, .repeats_elsewhere = repeats_elsewhere};
    uint32_t wrong = 0;
    for (uint64_t seed = 1; seed <= SICK_WORLDS; seed++) {
        landworld_config config = config_of(seed);
        config.faults.main_breaks = 0;
        config.faults.repair_of_nothing = false;
        for (uint32_t machine = 0; machine < config.machines; machine++) config.faults.machines[machine] = LANDWORLD_SOUND;
        config.faults.machines[0] = LANDWORLD_SICK;
        CHECK(test, landworld_invent(&kit_plan, &config) && kit_run(&rule));
        wrong += kit_score.wrongly_sent_back;
    }
    return wrong;
}

static void t_a_sick_machine_gives_less_wrong_blame_with_repeats_elsewhere(ctest_t *test) {
    CHECK(test, wrong_blame(test, 1, true) * 10u < wrong_blame(test, 1, false));
    CHECK(test, wrong_blame(test, LANDPLAIN_BATCH, true) * 10u < wrong_blame(test, LANDPLAIN_BATCH, false));
}

CTEST_SUITE("landplain_random",
            {"every_change_has_exactly_one_fate", t_every_change_has_exactly_one_fate},
            {"a_sick_machine_gives_less_wrong_blame_with_repeats_elsewhere",
             t_a_sick_machine_gives_less_wrong_blame_with_repeats_elsewhere})
