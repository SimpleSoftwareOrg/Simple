#include <stdint.h>

#include "apps/club/app/tests/club_sweep.h"
#include "ctest/ctest.h"

static void club_crash_fresh_337_344(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[42]);
}

static void club_crash_fresh_345_352(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[43]);
}

static void club_crash_fresh_353_360(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[44]);
}

static void club_crash_fresh_361_368(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[45]);
}

static void club_crash_fresh_369_376(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[46]);
}

static void club_crash_fresh_377_384(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[47]);
}

static void club_crash_fresh_385_392(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[48]);
}

static void club_crash_fresh_393_400(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[49]);
}

static void club_crash_fresh_401_408(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[50]);
}

static void club_crash_fresh_409_416(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[51]);
}

static void club_crash_fresh_417_424(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[52]);
}

static void club_crash_fresh_425_432(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[53]);
}

static void club_crash_fresh_433_440(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[54]);
}

CTEST_SUITE("club_crash_start_more",
            {"a_crash_at_points_337_to_344_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_337_344},
            {"a_crash_at_points_345_to_352_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_345_352},
            {"a_crash_at_points_353_to_360_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_353_360},
            {"a_crash_at_points_361_to_368_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_361_368},
            {"a_crash_at_points_369_to_376_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_369_376},
            {"a_crash_at_points_377_to_384_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_377_384},
            {"a_crash_at_points_385_to_392_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_385_392},
            {"a_crash_at_points_393_to_400_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_393_400},
            {"a_crash_at_points_401_to_408_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_401_408},
            {"a_crash_at_points_409_to_416_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_409_416},
            {"a_crash_at_points_417_to_424_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_417_424},
            {"a_crash_at_points_425_to_432_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_425_432},
            {"a_crash_at_points_433_to_440_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_433_440})
