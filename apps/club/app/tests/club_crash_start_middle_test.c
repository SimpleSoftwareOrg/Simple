#include <stdint.h>

#include "apps/club/app/tests/club_sweep.h"
#include "ctest/ctest.h"

static void club_crash_fresh_113_120(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[14]);
}

static void club_crash_fresh_121_128(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[15]);
}

static void club_crash_fresh_129_136(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[16]);
}

static void club_crash_fresh_137_144(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[17]);
}

static void club_crash_fresh_145_152(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[18]);
}

static void club_crash_fresh_153_160(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[19]);
}

static void club_crash_fresh_161_168(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[20]);
}

static void club_crash_fresh_169_176(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[21]);
}

static void club_crash_fresh_177_184(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[22]);
}

static void club_crash_fresh_185_192(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[23]);
}

static void club_crash_fresh_193_200(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[24]);
}

static void club_crash_fresh_201_208(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[25]);
}

static void club_crash_fresh_209_216(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[26]);
}

static void club_crash_fresh_217_224(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[27]);
}

CTEST_SUITE("club_crash_start_middle",
            {"a_crash_at_points_113_to_120_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_113_120},
            {"a_crash_at_points_121_to_128_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_121_128},
            {"a_crash_at_points_129_to_136_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_129_136},
            {"a_crash_at_points_137_to_144_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_137_144},
            {"a_crash_at_points_145_to_152_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_145_152},
            {"a_crash_at_points_153_to_160_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_153_160},
            {"a_crash_at_points_161_to_168_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_161_168},
            {"a_crash_at_points_169_to_176_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_169_176},
            {"a_crash_at_points_177_to_184_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_177_184},
            {"a_crash_at_points_185_to_192_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_185_192},
            {"a_crash_at_points_193_to_200_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_193_200},
            {"a_crash_at_points_201_to_208_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_201_208},
            {"a_crash_at_points_209_to_216_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_209_216},
            {"a_crash_at_points_217_to_224_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_217_224})
