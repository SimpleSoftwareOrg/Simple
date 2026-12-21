#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"

enum { FRONT_NUMBER = CLUB_FRONT + 1, LEAST_POINTS = 25 };

static const club_sim_range more_ranges[4] = {{337, 348}, {349, 360}, {361, 372}, {373, 384}};

static void club_crash_more_sweep(ctest_t *test, club_sim_range range) {
    uint64_t points = club_sim_clean_points(false);
    CHECK(test, points >= LEAST_POINTS);
    for (uint64_t point = range.first; point <= range.last && point <= points; point++) {
        CHECK(test, club_sim_until(false, point));
        CHECK_EQ_U64(test, club_sim_crash_left(FRONT_NUMBER, MCP_OUTCALL_REQUEST), CLUB_SIM_SOUND);
    }
}

static void club_crash_more_337_348(ctest_t *test) {
    club_crash_more_sweep(test, more_ranges[0]);
}

static void club_crash_more_349_360(ctest_t *test) {
    club_crash_more_sweep(test, more_ranges[1]);
}

static void club_crash_more_361_372(ctest_t *test) {
    club_crash_more_sweep(test, more_ranges[2]);
}

static void club_crash_more_373_384(ctest_t *test) {
    club_crash_more_sweep(test, more_ranges[3]);
}

CTEST_SUITE("club_crash_start_more",
            {"a_crash_at_points_337_to_348_of_a_fresh_start_recovers_a_prefix", club_crash_more_337_348},
            {"a_crash_at_points_349_to_360_of_a_fresh_start_recovers_a_prefix", club_crash_more_349_360},
            {"a_crash_at_points_361_to_372_of_a_fresh_start_recovers_a_prefix", club_crash_more_361_372},
            {"a_crash_at_points_373_to_384_of_a_fresh_start_recovers_a_prefix", club_crash_more_373_384})
