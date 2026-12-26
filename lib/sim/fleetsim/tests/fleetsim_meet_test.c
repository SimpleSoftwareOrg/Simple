#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/fleetsim/tests/fleetkit.h"

enum { HOSTS = 4, AT_MS = 10000, MEET_MS = 20000, END_MS = 30000, STALL_END_MS = 35000, LONG_MS = 60000, SOON_MS = 10000,
       QUIET_MS = 600000, SHORT_DELAY_MS = 9000 };

static bool run_to(uint64_t world_ms) {
    return fleetsim_run_to(&fleetkit_world.fleet, world_ms);
}

static uint32_t taken_between(uint64_t begin_ms, uint64_t end_ms) {
    const bool good = run_to(begin_ms);
    const uint32_t taken = fleetkit_world.from[1].taken;
    return good && run_to(end_ms) ? fleetkit_world.from[1].taken - taken : 0;
}

static void t_frames_sent_after_a_delay_are_on_time(ctest_t *test) {
    static const int32_t amounts[] = {SHORT_DELAY_MS, LONG_MS, FLEETSIM_DELAY_MOST_MS};
    uint32_t usual;
    CHECK(test, fleetkit_open_with(HOSTS, NULL, 0));
    usual = taken_between(MEET_MS, MEET_MS + SOON_MS);
    CHECK(test, usual >= SOON_MS / FLEETSIM_BEAT_MS);
    for (uint32_t index = 0; index < sizeof amounts / sizeof amounts[0]; index++) {
        const fleetsim_fault delay = {.at_ms = AT_MS, .lasts_ms = MEET_MS - AT_MS, .kind = FLEETSIM_LINK_DELAY, .amount = amounts[index], .host = 1};
        CHECK(test, fleetkit_open_with(HOSTS, &delay, 1));
        CHECK(test, taken_between(MEET_MS, MEET_MS + SOON_MS) >= usual);
        CHECK_EQ_U64(test, fleetkit_book()->nodes[1].health, NODEWORK_HEALTHY);
    }
}

static void t_a_long_delay_both_ways_does_not_fill_the_network(ctest_t *test) {
    const fleetsim_fault delays[] = {
        {.at_ms = AT_MS, .lasts_ms = LONG_MS, .kind = FLEETSIM_LINK_DELAY, .amount = FLEETSIM_DELAY_MOST_MS, .host = 1},
        {.at_ms = AT_MS, .lasts_ms = LONG_MS, .kind = FLEETSIM_LINK_DELAY, .amount = FLEETSIM_DELAY_MOST_MS, .other = 1},
    };
    CHECK(test, fleetkit_open_with(HOSTS, delays, 2));
    CHECK(test, run_to(AT_MS + LONG_MS + QUIET_MS + SOON_MS));
}

static bool open_in_order(const fleetsim_fault *rows, bool swapped) {
    const fleetsim_fault turned[] = {rows[swapped ? 1 : 0], rows[swapped ? 0 : 1]};
    return fleetkit_open_with(HOSTS, turned, 2);
}

static void t_a_stall_followed_by_a_stall_or_a_cut_lets_no_frame_out(ctest_t *test) {
    static const fleetsim_fault_kind kinds[] = {FLEETSIM_LINK_STALL, FLEETSIM_LINK_CUT};
    for (uint32_t round = 0; round < 4u; round++) {
        const fleetsim_fault rows[] = {
            {.at_ms = AT_MS, .lasts_ms = MEET_MS - AT_MS, .kind = FLEETSIM_LINK_STALL, .host = 1},
            {.at_ms = MEET_MS, .lasts_ms = END_MS - MEET_MS, .kind = kinds[round / 2u], .host = 1},
        };
        CHECK(test, open_in_order(rows, round % 2u != 0));
        CHECK_EQ_U64(test, taken_between(AT_MS, END_MS - 1), 0);
        CHECK(test, (taken_between(END_MS - 1, END_MS) != 0) == (kinds[round / 2u] == FLEETSIM_LINK_STALL));
        CHECK(test, taken_between(END_MS, END_MS + SOON_MS) != 0);
    }
}

static void t_a_machine_that_comes_back_in_a_stall_stands_still_to_its_end(ctest_t *test) {
    static const uint32_t begins_ms[] = {AT_MS, AT_MS + 1, MEET_MS};
    for (uint32_t round = 0; round < 6u; round++) {
        const uint32_t begin_ms = begins_ms[round / 2u];
        const fleetsim_fault rows[] = {
            {.at_ms = AT_MS, .lasts_ms = MEET_MS - AT_MS, .kind = FLEETSIM_MACHINE_CRASH, .host = 1},
            {.at_ms = begin_ms, .lasts_ms = STALL_END_MS - begin_ms, .kind = FLEETSIM_MACHINE_STALL, .host = 1},
        };
        CHECK(test, open_in_order(rows, round % 2u != 0));
        CHECK_EQ_U64(test, taken_between(MEET_MS, STALL_END_MS - 1), 0);
        CHECK_EQ_U64(test, fleetkit_world.from[1].opened, 1);
        CHECK(test, run_to(STALL_END_MS));
        CHECK_EQ_U64(test, fleetkit_world.from[1].opened, 2);
        CHECK(test, taken_between(STALL_END_MS, STALL_END_MS + SOON_MS) != 0);
        CHECK_EQ_U64(test, fleetkit_world.fleet.stops, 0);
    }
}

static void t_a_crash_ends_a_stall_that_began_before_it(ctest_t *test) {
    const fleetsim_fault rows[] = {
        {.at_ms = AT_MS, .lasts_ms = STALL_END_MS - AT_MS, .kind = FLEETSIM_MACHINE_STALL, .host = 1},
        {.at_ms = AT_MS + 1, .lasts_ms = MEET_MS - AT_MS - 1, .kind = FLEETSIM_MACHINE_CRASH, .host = 1},
    };
    for (uint32_t round = 0; round < 2u; round++) {
        CHECK(test, open_in_order(rows, round != 0) && run_to(MEET_MS - 1));
        CHECK_EQ_U64(test, fleetkit_world.from[1].opened, 1);
        CHECK(test, run_to(MEET_MS));
        CHECK_EQ_U64(test, fleetkit_world.from[1].opened, 2);
        CHECK(test, taken_between(MEET_MS, MEET_MS + SOON_MS) != 0);
    }
}

CTEST_SUITE("fleetsim_meet",
    {"frames_sent_after_a_delay_are_on_time", t_frames_sent_after_a_delay_are_on_time},
    {"a_long_delay_both_ways_does_not_fill_the_network", t_a_long_delay_both_ways_does_not_fill_the_network},
    {"a_stall_followed_by_a_stall_or_a_cut_lets_no_frame_out", t_a_stall_followed_by_a_stall_or_a_cut_lets_no_frame_out},
    {"a_machine_that_comes_back_in_a_stall_stands_still_to_its_end", t_a_machine_that_comes_back_in_a_stall_stands_still_to_its_end},
    {"a_crash_ends_a_stall_that_began_before_it", t_a_crash_ends_a_stall_that_began_before_it})
