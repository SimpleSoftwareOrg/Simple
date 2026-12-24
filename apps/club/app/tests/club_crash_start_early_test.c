#include <stdint.h>

#include "apps/club/app/tests/club_sweep.h"
#include "ctest/ctest.h"

static void club_crash_fresh_1_4(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[0]);
}

static void club_crash_fresh_5_8(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[1]);
}

static void club_crash_fresh_9_12(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[2]);
}

static void club_crash_fresh_13_16(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[3]);
}

static void club_crash_fresh_17_20(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[4]);
}

static void club_crash_fresh_21_24(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[5]);
}

static void club_crash_fresh_25_28(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[6]);
}

static void club_crash_fresh_29_32(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[7]);
}

static void club_crash_fresh_33_36(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[8]);
}

static void club_crash_fresh_37_40(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[9]);
}

static void club_crash_fresh_41_44(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[10]);
}

static void club_crash_fresh_45_48(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[11]);
}

static void club_crash_fresh_49_52(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[12]);
}

static void club_crash_fresh_53_56(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[13]);
}

static void club_crash_fresh_57_60(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[14]);
}

static void club_crash_fresh_61_64(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[15]);
}

static void club_crash_fresh_65_68(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[16]);
}

static void club_crash_fresh_69_72(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[17]);
}

static void club_crash_fresh_73_76(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[18]);
}

static void club_crash_fresh_77_80(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[19]);
}

static void club_crash_fresh_81_84(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[20]);
}

static void club_crash_fresh_85_88(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[21]);
}

static void club_crash_fresh_89_92(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[22]);
}

static void club_crash_fresh_93_96(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[23]);
}

static void club_crash_fresh_97_100(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[24]);
}

static void club_crash_fresh_101_104(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[25]);
}

static void club_crash_fresh_105_108(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[26]);
}

static void club_crash_fresh_109_112(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[27]);
}

CTEST_SUITE("club_crash_start_early",
            {"a_crash_at_points_1_to_4_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_1_4},
            {"a_crash_at_points_5_to_8_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_5_8},
            {"a_crash_at_points_9_to_12_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_9_12},
            {"a_crash_at_points_13_to_16_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_13_16},
            {"a_crash_at_points_17_to_20_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_17_20},
            {"a_crash_at_points_21_to_24_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_21_24},
            {"a_crash_at_points_25_to_28_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_25_28},
            {"a_crash_at_points_29_to_32_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_29_32},
            {"a_crash_at_points_33_to_36_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_33_36},
            {"a_crash_at_points_37_to_40_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_37_40},
            {"a_crash_at_points_41_to_44_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_41_44},
            {"a_crash_at_points_45_to_48_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_45_48},
            {"a_crash_at_points_49_to_52_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_49_52},
            {"a_crash_at_points_53_to_56_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_53_56},
            {"a_crash_at_points_57_to_60_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_57_60},
            {"a_crash_at_points_61_to_64_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_61_64},
            {"a_crash_at_points_65_to_68_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_65_68},
            {"a_crash_at_points_69_to_72_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_69_72},
            {"a_crash_at_points_73_to_76_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_73_76},
            {"a_crash_at_points_77_to_80_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_77_80},
            {"a_crash_at_points_81_to_84_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_81_84},
            {"a_crash_at_points_85_to_88_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_85_88},
            {"a_crash_at_points_89_to_92_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_89_92},
            {"a_crash_at_points_93_to_96_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_93_96},
            {"a_crash_at_points_97_to_100_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_97_100},
            {"a_crash_at_points_101_to_104_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_101_104},
            {"a_crash_at_points_105_to_108_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_105_108},
            {"a_crash_at_points_109_to_112_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_109_112})
