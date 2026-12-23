#include <stdbool.h>
#include <stdint.h>

#include "apps/club/app/tests/club_sim.h"
#include "ctest/ctest.h"

enum {
    CLUB_LOW_DISK_MINUTE_MS = 60000,
    CLUB_LOW_DISK_HOUR_MS = 3600000,
    CLUB_LOW_DISK_SEARCH_TURNS = 1000000,
    CLUB_LOW_DISK_TURNS_A_MINUTE = 180
};

static bool club_low_disk_two_calls_wait(void) {
    for (uint32_t turn = 0; turn < CLUB_LOW_DISK_SEARCH_TURNS; turn++) {
        if (club_sim_host.memory.calls.count >= 2u) return true;
        if (hostsim_turn(&club_sim_host) != HOSTSIM_RUNNING) return false;
    }
    return false;
}

static void club_low_disk_fill(void) {
    club_disk_room(club_sim_host.memory.host.push_mark - 1u);
}

static uint32_t club_low_disk_turns_of_a_minute(void) {
    uint64_t until = hostsim_now(&club_sim_host) + CLUB_LOW_DISK_MINUTE_MS;
    uint32_t turns = 0;
    while (hostsim_now(&club_sim_host) < until && turns < CLUB_LOW_DISK_SEARCH_TURNS) {
        if (hostsim_turn(&club_sim_host) != HOSTSIM_RUNNING) return CLUB_LOW_DISK_SEARCH_TURNS;
        turns++;
    }
    return turns;
}

static void club_low_disk_t_a_held_answer_does_not_spin(ctest_t *test) {
    uint64_t sent;
    CHECK(test, club_sim_fresh(club_sim_root(0)));
    CHECK(test, club_low_disk_two_calls_wait());
    club_low_disk_fill();
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, CLUB_LOW_DISK_MINUTE_MS), HOSTSIM_RUNNING);
    CHECK(test, club_sim_host.memory.loop.low_space);
    CHECK(test, club_sim_host.memory.calls.inlet.holding);
    CHECK(test, club_low_disk_turns_of_a_minute() <= CLUB_LOW_DISK_TURNS_A_MINUTE);
    sent = hostsim_exchanges(&club_sim_host);
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, CLUB_LOW_DISK_HOUR_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_exchanges(&club_sim_host), sent);
    club_disk_room_back();
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, 2000), HOSTSIM_RUNNING);
    CHECK(test, !club_sim_host.memory.loop.low_space);
    CHECK(test, !club_sim_host.memory.calls.inlet.holding);
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, CLUB_LOW_DISK_HOUR_MS), HOSTSIM_RUNNING);
    CHECK(test, hostsim_exchanges(&club_sim_host) > sent);
    CHECK(test, club_sim_stopped());
}

static void club_low_disk_t_a_start_with_a_full_disk(ctest_t *test) {
    uint64_t began;
    CHECK(test, club_sim_fresh(club_sim_root(0)));
    club_low_disk_fill();
    CHECK(test, club_sim_stopped());
    began = hostsim_now(&club_sim_host);
    CHECK_EQ_I64(test, hostsim_start(&club_sim_host), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, hostsim_now(&club_sim_host) - began, 0);
    CHECK(test, club_sim_host.memory.loop.low_space);
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, CLUB_LOW_DISK_HOUR_MS), HOSTSIM_RUNNING);
    club_disk_room_back();
    CHECK_EQ_I64(test, hostsim_run_for(&club_sim_host, CLUB_LOW_DISK_HOUR_MS), HOSTSIM_RUNNING);
    CHECK(test, !club_sim_host.memory.loop.low_space);
    CHECK(test, club_sim_stopped());
}

CTEST_SUITE("club_low_disk", {"a_held_answer_does_not_spin", club_low_disk_t_a_held_answer_does_not_spin},
            {"a_start_with_a_full_disk", club_low_disk_t_a_start_with_a_full_disk})
