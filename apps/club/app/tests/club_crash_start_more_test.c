#include <stdint.h>

#include "apps/club/app/tests/club_sweep.h"
#include "ctest/ctest.h"

static void club_crash_fresh_337_340(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[84]);
}

static void club_crash_fresh_341_344(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[85]);
}

static void club_crash_fresh_345_348(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[86]);
}

static void club_crash_fresh_349_352(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[87]);
}

static void club_crash_fresh_353_356(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[88]);
}

static void club_crash_fresh_357_360(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[89]);
}

static void club_crash_fresh_361_364(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[90]);
}

static void club_crash_fresh_365_368(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[91]);
}

static void club_crash_fresh_369_372(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[92]);
}

static void club_crash_fresh_373_376(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[93]);
}

static void club_crash_fresh_377_380(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[94]);
}

static void club_crash_fresh_381_384(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[95]);
}

static void club_crash_fresh_385_388(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[96]);
}

CTEST_SUITE("club_crash_start_more",
            {"a_crash_at_points_337_to_340_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_337_340},
            {"a_crash_at_points_341_to_344_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_341_344},
            {"a_crash_at_points_345_to_348_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_345_348},
            {"a_crash_at_points_349_to_352_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_349_352},
            {"a_crash_at_points_353_to_356_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_353_356},
            {"a_crash_at_points_357_to_360_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_357_360},
            {"a_crash_at_points_361_to_364_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_361_364},
            {"a_crash_at_points_365_to_368_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_365_368},
            {"a_crash_at_points_369_to_372_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_369_372},
            {"a_crash_at_points_373_to_376_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_373_376},
            {"a_crash_at_points_377_to_380_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_377_380},
            {"a_crash_at_points_381_to_384_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_381_384},
            {"a_crash_at_points_385_to_388_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_385_388})
