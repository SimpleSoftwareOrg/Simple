#include <stdint.h>

#include "apps/club/app/tests/club_sweep.h"
#include "ctest/ctest.h"

static void club_crash_restart_1_8(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[0]);
}

static void club_crash_restart_9_16(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[1]);
}

static void club_crash_restart_17_24(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[2]);
}

static void club_crash_restart_25_32(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[3]);
}

static void club_crash_restart_33_40(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[4]);
}

static void club_crash_restart_41_48(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[5]);
}

static void club_crash_restart_49_56(ctest_t *test) {
    club_sweep(test, true, club_sweep_restart[6]);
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
            {"a_crash_at_points_1_to_8_of_a_restart_recovers_a_prefix", club_crash_restart_1_8},
            {"a_crash_at_points_9_to_16_of_a_restart_recovers_a_prefix", club_crash_restart_9_16},
            {"a_crash_at_points_17_to_24_of_a_restart_recovers_a_prefix", club_crash_restart_17_24},
            {"a_crash_at_points_25_to_32_of_a_restart_recovers_a_prefix", club_crash_restart_25_32},
            {"a_crash_at_points_33_to_40_of_a_restart_recovers_a_prefix", club_crash_restart_33_40},
            {"a_crash_at_points_41_to_48_of_a_restart_recovers_a_prefix", club_crash_restart_41_48},
            {"a_crash_at_points_49_to_56_of_a_restart_recovers_a_prefix", club_crash_restart_49_56})
