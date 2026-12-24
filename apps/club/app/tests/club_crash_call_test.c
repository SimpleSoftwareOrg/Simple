#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"

enum { FRONT_NUMBER = CLUB_FRONT + 1, LEAST_POINTS = 12, CALL_CASES = 5 };

static const club_sim_range call_ranges[CALL_CASES] = {{1, 5}, {6, 10}, {11, 16}, {17, 22}, {23, 34}};

static const char LIST[] = "\"action\":\"list\"";

static uint32_t asked;

static bool call_until(uint64_t point) {
    if (!club_sim_fresh(club_sim_root(0))) return false;
    if (point > 0 && !club_sim_die_at(point)) return false;
    asked = club_sim_tool("people", LIST);
    if (asked == 0) return false;
    (void)hostsim_settle(&club_sim_host);
    return true;
}

static uint64_t clean_points(void) {
    uint64_t before;
    uint64_t points;
    if (!club_sim_fresh(club_sim_root(0))) return 0;
    before = club_sim_points();
    asked = club_sim_tool("people", LIST);
    if (asked == 0 || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return 0;
    points = club_sim_points() - before;
    if (!club_sim_served(hostsim_answer_of(&club_sim_host, asked)) || !club_sim_stopped()) return 0;
    return club_sim_walk(&club_sim_clean) ? points : 0;
}

static uint32_t check_left(ctest_t *test) {
    bool answered = hostsim_answer_of(&club_sim_host, asked).len > 0;
    CHECK(test, !hostsim_running(&club_sim_host));
    CHECK(test, club_sim_walk_left(&club_sim_walked));
    CHECK(test, !answered || walk_kit_kinds(&club_sim_walked, FRONT_NUMBER, MCP_HTTP_SEND) > 0);
    CHECK_EQ_U64(test, club_sim_crash_left(FRONT_NUMBER, MCP_OUTCALL_REQUEST), CLUB_SIM_SOUND);
    return answered ? 1u : 0u;
}

static uint32_t sweep(ctest_t *test, club_sim_range range) {
    uint64_t points = clean_points();
    uint32_t answered = 0;
    CHECK(test, points >= LEAST_POINTS);
    for (uint64_t point = range.first; point <= range.last && point <= points; point++) {
        CHECK(test, call_until(point));
        answered += check_left(test);
    }
    return answered;
}

static void sweep_before_the_answer(ctest_t *test, club_sim_range range) {
    CHECK(test, sweep(test, range) <= range.last - range.first);
}

static void t_a_reply_never_leaves_before_its_commit_at_points_1_to_5(ctest_t *test) {
    sweep_before_the_answer(test, call_ranges[0]);
}

static void t_a_reply_never_leaves_before_its_commit_at_points_6_to_10(ctest_t *test) {
    sweep_before_the_answer(test, call_ranges[1]);
}

static void t_a_reply_never_leaves_before_its_commit_at_points_11_to_16(ctest_t *test) {
    sweep_before_the_answer(test, call_ranges[2]);
}

static void t_a_reply_never_leaves_before_its_commit_at_points_17_to_22(ctest_t *test) {
    CHECK(test, sweep(test, call_ranges[3]) > 0);
}

static void t_a_reply_never_leaves_before_its_commit_at_points_23_to_34(ctest_t *test) {
    CHECK(test, sweep(test, call_ranges[4]) > 0);
}

static void t_the_split_sweeps_cover_every_crash_point_of_a_call_once(ctest_t *test) {
    uint64_t points = clean_points();
    CHECK(test, points >= LEAST_POINTS);
    CHECK_EQ_U64(test, club_sim_ranges_cover(call_ranges, CALL_CASES, points), points);
}

CTEST_SUITE("club_crash_call",
            {"a_reply_never_leaves_before_its_commit_at_points_1_to_5",
             t_a_reply_never_leaves_before_its_commit_at_points_1_to_5},
            {"a_reply_never_leaves_before_its_commit_at_points_6_to_10",
             t_a_reply_never_leaves_before_its_commit_at_points_6_to_10},
            {"a_reply_never_leaves_before_its_commit_at_points_11_to_16",
             t_a_reply_never_leaves_before_its_commit_at_points_11_to_16},
            {"a_reply_never_leaves_before_its_commit_at_points_17_to_22",
             t_a_reply_never_leaves_before_its_commit_at_points_17_to_22},
            {"a_reply_never_leaves_before_its_commit_at_points_23_to_34",
             t_a_reply_never_leaves_before_its_commit_at_points_23_to_34},
            {"the_split_sweeps_cover_every_crash_point_of_a_call_once",
             t_the_split_sweeps_cover_every_crash_point_of_a_call_once})
