#include <stdint.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"

enum { FRONT_NUMBER = CLUB_FRONT + 1, LEAST_POINTS = 25 };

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

CTEST_SUITE("club_crash_replay",
            {"a_file_recovered_from_a_crashed_start_replays_the_same", t_a_file_recovered_from_a_crashed_start_replays_the_same},
            {"one_changed_byte_anywhere_in_the_recovered_states_is_caught", t_one_changed_byte_anywhere_in_the_recovered_states_is_caught})
