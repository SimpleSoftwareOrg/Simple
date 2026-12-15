#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"

enum { FRONT_NUMBER = CLUB_FRONT + 1, LEAST_POINTS = 25, FRESH_CASES = 20, RESTART_CASES = 5 };

static const club_sim_range fresh_ranges[FRESH_CASES] = {
    {1, 12},    {13, 24},   {25, 36},   {37, 48},   {49, 60},   {61, 72},   {73, 84},   {85, 96},
    {97, 108},  {109, 120}, {121, 132}, {133, 144}, {145, 156}, {157, 168}, {169, 180}, {181, 192},
    {193, 204},
    {205, 216},
    {217, 220},
    {221, 232},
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

static void t_a_crash_at_points_217_to_220_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[18]);
}

static void t_a_crash_at_points_221_to_232_of_a_fresh_start_recovers_a_prefix(ctest_t *test) {
    sweep(test, false, fresh_ranges[19]);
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

static void t_the_split_sweeps_cover_every_crash_point_once(ctest_t *test) {
    uint64_t fresh = club_sim_clean_points(false);
    uint64_t restart = club_sim_clean_points(true);
    CHECK(test, fresh > 0 && restart > 0);
    CHECK_EQ_U64(test, club_sim_ranges_cover(fresh_ranges, FRESH_CASES, fresh), fresh);
    CHECK_EQ_U64(test, club_sim_ranges_cover(restart_ranges, RESTART_CASES, restart), restart);
}

static void t_a_fresh_start_has_232_crash_points_and_a_restart_52(ctest_t *test) {
    CHECK_EQ_U64(test, club_sim_clean_points(false), 232);
    CHECK_EQ_U64(test, club_sim_clean_points(true), 52);
}

static void t_a_file_recovered_from_a_crashed_start_replays_the_same(ctest_t *test) {
    CHECK(test, club_sim_clean_points(false) >= LEAST_POINTS);
    CHECK(test, club_sim_until(false, LEAST_POINTS));
    CHECK_EQ_U64(test, club_sim_crash_left(FRONT_NUMBER, MCP_OUTCALL_REQUEST), CLUB_SIM_SOUND);
    CHECK(test, club_sim_replays_same());
}

static void t_one_changed_byte_anywhere_in_the_recovered_states_is_caught(ctest_t *test) {
    uint64_t bytes;
    CHECK(test, club_sim_clean_points(false) >= LEAST_POINTS);
    CHECK(test, club_sim_until(false, LEAST_POINTS));
    CHECK_EQ_U64(test, club_sim_crash_left(FRONT_NUMBER, MCP_OUTCALL_REQUEST), CLUB_SIM_SOUND);
    bytes = club_sim_state_bytes();
    CHECK(test, bytes > 0);
    CHECK(test, club_sim_flip_caught(0));
    CHECK(test, club_sim_flip_caught(bytes / 2u));
    CHECK(test, club_sim_flip_caught(bytes - 1u));
}

CTEST_SUITE("club_crash_start",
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
            {"a_crash_at_points_217_to_220_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_217_to_220_of_a_fresh_start_recovers_a_prefix},
            {"a_crash_at_points_221_to_232_of_a_fresh_start_recovers_a_prefix", t_a_crash_at_points_221_to_232_of_a_fresh_start_recovers_a_prefix},
            {"a_crash_at_points_1_to_12_of_a_restart_recovers_a_prefix", t_a_crash_at_points_1_to_12_of_a_restart_recovers_a_prefix},
            {"a_crash_at_points_13_to_24_of_a_restart_recovers_a_prefix", t_a_crash_at_points_13_to_24_of_a_restart_recovers_a_prefix},
            {"a_crash_at_points_25_to_36_of_a_restart_recovers_a_prefix", t_a_crash_at_points_25_to_36_of_a_restart_recovers_a_prefix},
            {"a_crash_at_points_37_to_48_of_a_restart_recovers_a_prefix", t_a_crash_at_points_37_to_48_of_a_restart_recovers_a_prefix},
            {"a_crash_at_points_49_to_60_of_a_restart_recovers_a_prefix", t_a_crash_at_points_49_to_60_of_a_restart_recovers_a_prefix},
            {"the_split_sweeps_cover_every_crash_point_once", t_the_split_sweeps_cover_every_crash_point_once},
            {"a_fresh_start_has_232_crash_points_and_a_restart_52", t_a_fresh_start_has_232_crash_points_and_a_restart_52},
            {"a_file_recovered_from_a_crashed_start_replays_the_same", t_a_file_recovered_from_a_crashed_start_replays_the_same},
            {"one_changed_byte_anywhere_in_the_recovered_states_is_caught", t_one_changed_byte_anywhere_in_the_recovered_states_is_caught})
