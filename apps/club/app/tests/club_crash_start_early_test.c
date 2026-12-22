#include <stdint.h>

#include "apps/club/app/tests/club_sweep.h"
#include "ctest/ctest.h"

static void club_crash_fresh_1_8(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[0]);
}

static void club_crash_fresh_9_16(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[1]);
}

static void club_crash_fresh_17_24(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[2]);
}

static void club_crash_fresh_25_32(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[3]);
}

static void club_crash_fresh_33_40(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[4]);
}

static void club_crash_fresh_41_48(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[5]);
}

static void club_crash_fresh_49_56(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[6]);
}

static void club_crash_fresh_57_64(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[7]);
}

static void club_crash_fresh_65_72(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[8]);
}

static void club_crash_fresh_73_80(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[9]);
}

static void club_crash_fresh_81_88(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[10]);
}

static void club_crash_fresh_89_96(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[11]);
}

static void club_crash_fresh_97_104(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[12]);
}

static void club_crash_fresh_105_112(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[13]);
}

CTEST_SUITE("club_crash_start_early",
            {"a_crash_at_points_1_to_8_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_1_8},
            {"a_crash_at_points_9_to_16_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_9_16},
            {"a_crash_at_points_17_to_24_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_17_24},
            {"a_crash_at_points_25_to_32_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_25_32},
            {"a_crash_at_points_33_to_40_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_33_40},
            {"a_crash_at_points_41_to_48_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_41_48},
            {"a_crash_at_points_49_to_56_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_49_56},
            {"a_crash_at_points_57_to_64_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_57_64},
            {"a_crash_at_points_65_to_72_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_65_72},
            {"a_crash_at_points_73_to_80_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_73_80},
            {"a_crash_at_points_81_to_88_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_81_88},
            {"a_crash_at_points_89_to_96_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_89_96},
            {"a_crash_at_points_97_to_104_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_97_104},
            {"a_crash_at_points_105_to_112_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_105_112})
