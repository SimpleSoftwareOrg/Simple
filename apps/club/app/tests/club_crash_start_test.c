#include <stdint.h>

#include "apps/club/app/tests/club_sweep.h"
#include "ctest/ctest.h"

static void club_crash_restart_1_4(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[0]);
}

static void club_crash_restart_5_8(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[1]);
}

static void club_crash_restart_9_12(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[2]);
}

static void club_crash_restart_13_16(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[3]);
}

static void club_crash_restart_17_20(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[4]);
}

static void club_crash_restart_21_24(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[5]);
}

static void club_crash_restart_25_28(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[6]);
}

static void club_crash_restart_29_32(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[7]);
}

static void club_crash_restart_33_36(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[8]);
}

static void club_crash_restart_37_40(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[9]);
}

static void club_crash_restart_41_44(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[10]);
}

static void club_crash_restart_45_48(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[11]);
}

static void club_crash_restart_49_52(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[12]);
}

static void t_cover(ctest_t *test) {
    uint64_t fresh = club_sim_clean_points(false);
    uint64_t restart = club_sim_clean_points(true);
    CHECK(test, fresh > 0 && restart > 0);
    CHECK_EQ_U64(test, club_sim_ranges_cover(club_sweep_fresh, CLUB_SWEEP_FRESH_CASES, fresh), fresh);
    CHECK_EQ_U64(test, club_sim_ranges_cover(club_sweep_restart, CLUB_SWEEP_RESTART_CASES, restart), restart);
}

static void t_counts(ctest_t *test) {
    CHECK_EQ_U64(test, club_sim_clean_points(false), 388);
    CHECK_EQ_U64(test, club_sim_clean_points(true), 52);
}

CTEST_SUITE("club_crash_start",
            {"the_split_sweeps_cover_every_crash_point_once", t_cover},
            {"a_fresh_start_has_388_crash_points_and_a_restart_52", t_counts},
            {"a_crash_at_points_1_to_4_of_a_restart_recovers_a_prefix", club_crash_restart_1_4},
            {"a_crash_at_points_5_to_8_of_a_restart_recovers_a_prefix", club_crash_restart_5_8},
            {"a_crash_at_points_9_to_12_of_a_restart_recovers_a_prefix", club_crash_restart_9_12},
            {"a_crash_at_points_13_to_16_of_a_restart_recovers_a_prefix", club_crash_restart_13_16},
            {"a_crash_at_points_17_to_20_of_a_restart_recovers_a_prefix", club_crash_restart_17_20},
            {"a_crash_at_points_21_to_24_of_a_restart_recovers_a_prefix", club_crash_restart_21_24},
            {"a_crash_at_points_25_to_28_of_a_restart_recovers_a_prefix", club_crash_restart_25_28},
            {"a_crash_at_points_29_to_32_of_a_restart_recovers_a_prefix", club_crash_restart_29_32},
            {"a_crash_at_points_33_to_36_of_a_restart_recovers_a_prefix", club_crash_restart_33_36},
            {"a_crash_at_points_37_to_40_of_a_restart_recovers_a_prefix", club_crash_restart_37_40},
            {"a_crash_at_points_41_to_44_of_a_restart_recovers_a_prefix", club_crash_restart_41_44},
            {"a_crash_at_points_45_to_48_of_a_restart_recovers_a_prefix", club_crash_restart_45_48},
            {"a_crash_at_points_49_to_52_of_a_restart_recovers_a_prefix", club_crash_restart_49_52})
