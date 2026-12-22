#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"

enum { FRONT_NUMBER = CLUB_FRONT + 1, LEAST_POINTS = 25, FRESH_CASES = 32, RESTART_CASES = 5 };

static const club_sim_range fresh_ranges[FRESH_CASES] = {
    {1, 12},    {13, 24},   {25, 36},   {37, 48},   {49, 60},   {61, 72},   {73, 84},   {85, 96},
    {97, 108},  {109, 120}, {121, 132}, {133, 144}, {145, 156}, {157, 168}, {169, 180}, {181, 192},
    {193, 204}, {205, 216}, {217, 228}, {229, 240}, {241, 252}, {253, 264}, {265, 276}, {277, 288},
    {289, 300}, {301, 312}, {313, 324}, {325, 336}, {337, 348}, {349, 360}, {361, 372}, {373, 384},
};

static const club_sim_range restart_ranges[RESTART_CASES] = {{1, 12}, {13, 24}, {25, 36}, {37, 48}, {49, 60}};

static void sweep(ctest_t *test, bool restart, club_sim_range range) {
    uint64_t points = club_sim_clean_points(restart);
    CHECK(test, points >= LEAST_POINTS);
    for (uint64_t point = range.first; point <= range.last && point <= points; point++) {
        CHECK(test, club_sim_until(restart, point));
        CHECK_EQ_U64(test, club_sim_crash_left(FRONT_NUMBER, MCP_OUTCALL_REQUEST), CLUB_SIM_SOUND);
    }
}

static void t_a_crash_at_points_1_to_12_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[0]);
}

static void t_a_crash_at_points_13_to_24_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[1]);
}

static void t_a_crash_at_points_25_to_36_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[2]);
}

static void t_a_crash_at_points_37_to_48_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[3]);
}

static void t_a_crash_at_points_49_to_60_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[4]);
}

static void t_a_crash_at_points_61_to_72_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[5]);
}

static void t_a_crash_at_points_73_to_84_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[6]);
}

static void t_a_crash_at_points_85_to_96_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[7]);
}

static void t_a_crash_at_points_97_to_108_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[8]);
}

static void t_a_crash_at_points_109_to_120_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[9]);
}

static void t_a_crash_at_points_121_to_132_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[10]);
}

static void t_a_crash_at_points_133_to_144_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[11]);
}

static void t_a_crash_at_points_145_to_156_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[12]);
}

static void t_a_crash_at_points_157_to_168_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[13]);
}

static void t_a_crash_at_points_169_to_180_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[14]);
}

static void t_a_crash_at_points_181_to_192_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[15]);
}

static void t_a_crash_at_points_193_to_204_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[16]);
}

static void t_a_crash_at_points_205_to_216_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[17]);
}

static void t_a_crash_at_points_217_to_228_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[18]);
}

static void t_a_crash_at_points_229_to_240_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[19]);
}

static void t_a_crash_at_points_241_to_252_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[20]);
}

static void t_a_crash_at_points_253_to_264_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[21]);
}

static void t_a_crash_at_points_265_to_276_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[22]);
}

static void t_a_crash_at_points_277_to_288_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[23]);
}

static void t_a_crash_at_points_289_to_300_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[24]);
}

static void t_a_crash_at_points_301_to_312_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[25]);
}

static void t_a_crash_at_points_313_to_324_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[26]);
}

static void t_a_crash_at_points_325_to_336_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[27]);
}

static void t_a_crash_at_points_1_to_12_of_a_restart_recovers_a_prefix(ctest_t *test) {
    sweep(test, true, restart_ranges[0]);
}

static void t_a_crash_at_points_13_to_24_of_a_restart_recovers_a_prefix(ctest_t *test) {
    sweep(test, true, restart_ranges[1]);
}

static void t_a_crash_at_points_25_to_36_of_a_restart_recovers_a_prefix(ctest_t *test) {
    sweep(test, true, restart_ranges[2]);
}

static void t_a_crash_at_points_37_to_48_of_a_restart_recovers_a_prefix(ctest_t *test) {
    sweep(test, true, restart_ranges[3]);
}

static void t_a_crash_at_points_49_to_60_of_a_restart_recovers_a_prefix(ctest_t *test) {
    sweep(test, true, restart_ranges[4]);
}

static void t_cover(ctest_t *test) {
    uint64_t fresh = club_sim_clean_points(false);
    uint64_t restart = club_sim_clean_points(true);
    CHECK(test, fresh > 0 && restart > 0);
    CHECK_EQ_U64(test, club_sim_ranges_cover(fresh_ranges, FRESH_CASES, fresh), fresh);
    CHECK_EQ_U64(test, club_sim_ranges_cover(restart_ranges, RESTART_CASES, restart), restart);
}

static void t_counts(ctest_t *test) {
    CHECK_EQ_U64(test, club_sim_clean_points(false), 384);
    CHECK_EQ_U64(test, club_sim_clean_points(true), 52);
}

static const ctest_case_t club_crash_start_cases[] = {
    {"the_split_sweeps_cover_every_crash_point_once", t_cover},
    {"a_fresh_start_has_384_crash_points_and_a_restart_52", t_counts},
    {"a_crash_at_points_1_to_12_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_1_to_12_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_13_to_24_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_13_to_24_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_25_to_36_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_25_to_36_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_37_to_48_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_37_to_48_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_49_to_60_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_49_to_60_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_61_to_72_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_61_to_72_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_73_to_84_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_73_to_84_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_85_to_96_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_85_to_96_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_97_to_108_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_97_to_108_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_109_to_120_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_109_to_120_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_121_to_132_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_121_to_132_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_133_to_144_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_133_to_144_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_145_to_156_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_145_to_156_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_157_to_168_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_157_to_168_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_169_to_180_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_169_to_180_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_181_to_192_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_181_to_192_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_193_to_204_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_193_to_204_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_205_to_216_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_205_to_216_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_217_to_228_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_217_to_228_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_229_to_240_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_229_to_240_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_241_to_252_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_241_to_252_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_253_to_264_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_253_to_264_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_265_to_276_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_265_to_276_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_277_to_288_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_277_to_288_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_289_to_300_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_289_to_300_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_301_to_312_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_301_to_312_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_313_to_324_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_313_to_324_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_325_to_336_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_325_to_336_of_a_fresh_start_recovers_a_prefix},
    {"a_crash_at_points_1_to_12_of_a_restart_recovers_a_prefix", t_a_crash_at_points_1_to_12_of_a_restart_recovers_a_prefix},
    {"a_crash_at_points_13_to_24_of_a_restart_recovers_a_prefix", t_a_crash_at_points_13_to_24_of_a_restart_recovers_a_prefix},
    {"a_crash_at_points_25_to_36_of_a_restart_recovers_a_prefix", t_a_crash_at_points_25_to_36_of_a_restart_recovers_a_prefix},
    {"a_crash_at_points_37_to_48_of_a_restart_recovers_a_prefix", t_a_crash_at_points_37_to_48_of_a_restart_recovers_a_prefix},
    {"a_crash_at_points_49_to_60_of_a_restart_recovers_a_prefix", t_a_crash_at_points_49_to_60_of_a_restart_recovers_a_prefix}
};

int main(int argc, char **argv) {
    return ctest_run(argc, argv, "club_crash_start", club_crash_start_cases,
                     sizeof club_crash_start_cases / sizeof club_crash_start_cases[0]);
}
