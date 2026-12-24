#include <stdint.h>

#include "apps/club/app/tests/club_sweep.h"
#include "ctest/ctest.h"

static void club_crash_fresh_113_116(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[28]);
}

static void club_crash_fresh_117_120(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[29]);
}

static void club_crash_fresh_121_124(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[30]);
}

static void club_crash_fresh_125_128(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[31]);
}

static void club_crash_fresh_129_132(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[32]);
}

static void club_crash_fresh_133_136(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[33]);
}

static void club_crash_fresh_137_140(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[34]);
}

static void club_crash_fresh_141_144(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[35]);
}

static void club_crash_fresh_145_148(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[36]);
}

static void club_crash_fresh_149_152(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[37]);
}

static void club_crash_fresh_153_156(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[38]);
}

static void club_crash_fresh_157_160(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[39]);
}

static void club_crash_fresh_161_164(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[40]);
}

static void club_crash_fresh_165_168(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[41]);
}

static void club_crash_fresh_169_172(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[42]);
}

static void club_crash_fresh_173_176(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[43]);
}

static void club_crash_fresh_177_180(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[44]);
}

static void club_crash_fresh_181_184(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[45]);
}

static void club_crash_fresh_185_188(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[46]);
}

static void club_crash_fresh_189_192(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[47]);
}

static void club_crash_fresh_193_196(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[48]);
}

static void club_crash_fresh_197_200(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[49]);
}

static void club_crash_fresh_201_204(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[50]);
}

static void club_crash_fresh_205_208(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[51]);
}

static void club_crash_fresh_209_212(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[52]);
}

static void club_crash_fresh_213_216(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[53]);
}

static void club_crash_fresh_217_220(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[54]);
}

static void club_crash_fresh_221_224(ctest_t *test) {
    club_sweep(test, false, club_sweep_fresh[55]);
}

CTEST_SUITE("club_crash_start_middle",
            {"a_crash_at_points_113_to_116_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_113_116},
            {"a_crash_at_points_117_to_120_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_117_120},
            {"a_crash_at_points_121_to_124_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_121_124},
            {"a_crash_at_points_125_to_128_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_125_128},
            {"a_crash_at_points_129_to_132_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_129_132},
            {"a_crash_at_points_133_to_136_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_133_136},
            {"a_crash_at_points_137_to_140_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_137_140},
            {"a_crash_at_points_141_to_144_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_141_144},
            {"a_crash_at_points_145_to_148_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_145_148},
            {"a_crash_at_points_149_to_152_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_149_152},
            {"a_crash_at_points_153_to_156_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_153_156},
            {"a_crash_at_points_157_to_160_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_157_160},
            {"a_crash_at_points_161_to_164_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_161_164},
            {"a_crash_at_points_165_to_168_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_165_168},
            {"a_crash_at_points_169_to_172_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_169_172},
            {"a_crash_at_points_173_to_176_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_173_176},
            {"a_crash_at_points_177_to_180_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_177_180},
            {"a_crash_at_points_181_to_184_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_181_184},
            {"a_crash_at_points_185_to_188_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_185_188},
            {"a_crash_at_points_189_to_192_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_189_192},
            {"a_crash_at_points_193_to_196_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_193_196},
            {"a_crash_at_points_197_to_200_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_197_200},
            {"a_crash_at_points_201_to_204_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_201_204},
            {"a_crash_at_points_205_to_208_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_205_208},
            {"a_crash_at_points_209_to_212_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_209_212},
            {"a_crash_at_points_213_to_216_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_213_216},
            {"a_crash_at_points_217_to_220_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_217_220},
            {"a_crash_at_points_221_to_224_of_a_fresh_start_recovers_a_prefix", club_crash_fresh_221_224})
