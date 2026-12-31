#include <stdint.h>

#include "apps/club/app/tests/club_sweep.h"
#include "ctest/ctest.h"

static void club_crash_fresh_225_232(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[28]);
}

static void club_crash_fresh_233_240(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[29]);
}

static void club_crash_fresh_241_248(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[30]);
}

static void club_crash_fresh_249_256(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[31]);
}

static void club_crash_fresh_257_264(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[32]);
}

static void club_crash_fresh_265_272(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[33]);
}

static void club_crash_fresh_273_280(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[34]);
}

static void club_crash_fresh_281_288(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[35]);
}

static void club_crash_fresh_289_296(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[36]);
}

static void club_crash_fresh_297_304(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[37]);
}

static void club_crash_fresh_305_312(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[38]);
}

static void club_crash_fresh_313_320(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[39]);
}

static void club_crash_fresh_321_328(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[40]);
}

static void club_crash_fresh_329_336(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[41]);
}

CTEST_SUITE("club_crash_start_late",
            {"a_crash_at_points_225_to_232_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_225_232},
            {"a_crash_at_points_233_to_240_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_233_240},
            {"a_crash_at_points_241_to_248_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_241_248},
            {"a_crash_at_points_249_to_256_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_249_256},
            {"a_crash_at_points_257_to_264_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_257_264},
            {"a_crash_at_points_265_to_272_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_265_272},
            {"a_crash_at_points_273_to_280_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_273_280},
            {"a_crash_at_points_281_to_288_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_281_288},
            {"a_crash_at_points_289_to_296_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_289_296},
            {"a_crash_at_points_297_to_304_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_297_304},
            {"a_crash_at_points_305_to_312_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_305_312},
            {"a_crash_at_points_313_to_320_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_313_320},
            {"a_crash_at_points_321_to_328_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_321_328},
            {"a_crash_at_points_329_to_336_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_329_336})
