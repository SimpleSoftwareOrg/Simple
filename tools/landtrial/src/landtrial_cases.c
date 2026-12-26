#include "tools/landtrial/landtrial.h"

enum { HOUR_S = 3600, MACHINES = 4, LEAST_SHARE = 10, BREAKS_AT_S = 6 * HOUR_S, TAKEN_BACK = 20, UNSTEADIES = 10, UNSTEADY = 5 };

const landtrial_case landtrial_cases[LANDTRIAL_CASES] = {
    {.name = "quick builds, few changes an hour", .changes = 200, .changes_an_hour = 6, .checks = 600, .check_most_s = 20, .build_fixed_s = 60,
     .breaks_permille = 60, .breaks_with_permille = 10, .unsteady_reds = 3, .unsteady_runs = 19, .ends_hours = 72},
    {.name = "quick builds, many changes an hour", .changes = 200, .changes_an_hour = 30, .checks = 600, .check_most_s = 20, .build_fixed_s = 60,
     .breaks_permille = 60, .breaks_with_permille = 10, .unsteady_reds = 3, .unsteady_runs = 19, .ends_hours = 24},
    {.name = "slow builds", .changes = 200, .changes_an_hour = 4, .checks = 600, .check_most_s = 70, .build_fixed_s = 300,
     .breaks_permille = 60, .breaks_with_permille = 10, .unsteady_reds = 3, .unsteady_runs = 19, .ends_hours = 120},
    {.name = "slow builds, 26% guilty changes", .changes = 200, .changes_an_hour = 4, .checks = 600, .check_most_s = 70, .build_fixed_s = 300,
     .breaks_permille = 220, .breaks_with_permille = 40, .unsteady_reds = 3, .unsteady_runs = 19, .ends_hours = 120},
    {.name = "main broken for an hour", .changes = 200, .changes_an_hour = 12, .checks = 600, .check_most_s = 20, .build_fixed_s = 60, .main_breaks = 1,
     .breaks_permille = 60, .breaks_with_permille = 10, .unsteady_reds = 3, .unsteady_runs = 19, .ends_hours = 48},
    {.name = "a machine always red for some checks", .changes = 200, .changes_an_hour = 12, .checks = 600, .check_most_s = 20, .build_fixed_s = 60,
     .breaks_permille = 60, .breaks_with_permille = 10, .unsteady_reds = 3, .unsteady_runs = 19, .ends_hours = 48, .sick_one_in = 60},
    {.name = "checks red in 7 of 11 runs", .changes = 200, .changes_an_hour = 6, .checks = 600, .check_most_s = 20, .build_fixed_s = 60,
     .breaks_permille = 60, .breaks_with_permille = 10, .unsteady_reds = 7, .unsteady_runs = 11, .ends_hours = 72, .is_only_shown = true},
};

void landtrial_world(landworld_config *world, const landtrial_case *tried, uint64_t seed) {
    *world = (landworld_config){.seed = seed, .packages = LANDWORLD_PACKAGES, .uses_most = 1, .checks = tried->checks, .machines = MACHINES,
                                .check_least_s = tried->check_most_s / LEAST_SHARE, .check_most_s = tried->check_most_s,
                                .changes = tried->changes, .changes_an_hour = tried->changes_an_hour, .build_fixed_s = tried->build_fixed_s};
    world->faults = (landworld_faults){.breaks_permille = tried->breaks_permille, .breaks_with_permille = tried->breaks_with_permille,
                                       .unsteadies_permille = UNSTEADIES, .unsteady_checks_permille = UNSTEADY,
                                       .unsteady_reds = tried->unsteady_reds, .unsteady_runs = tried->unsteady_runs,
                                       .taken_back_permille = TAKEN_BACK, .taken_back_within_s = HOUR_S, .main_breaks = tried->main_breaks,
                                       .main_breaks_at_s = BREAKS_AT_S, .main_mended_after_s = HOUR_S, .sick_one_in = tried->sick_one_in};
    if (tried->sick_one_in != 0) world->faults.machines[0] = LANDWORLD_SICK;
}
