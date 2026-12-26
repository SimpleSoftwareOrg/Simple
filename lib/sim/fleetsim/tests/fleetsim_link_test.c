#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/fleetsim/tests/fleetkit.h"

enum { HOSTS = 4, JOBS = 6, WORK_MS = 15000, START_MS = 2500, AT_MS = 8000, LASTS_MS = 30000, LASTS_SECONDS = 30, HALF = 500000,
       DELAY_MS = 9000, LONG_MS = 90000 };

static bool ask_jobs(void) {
    bool good = true;
    for (uint32_t job = 0; job < JOBS; job++) good = fleetkit_ask(WORK_MS + job * START_MS, job * START_MS) && good;
    return good;
}

static bool work_through(const fleetsim_fault *faults, uint32_t count) {
    return fleetkit_open_with(HOSTS, faults, count) && fleetkit_run(5) && ask_jobs() && fleetkit_run(600) &&
           fleetkit_work_is_done();
}

static bool work_through_both_ways(fleetsim_fault_kind kind, int32_t amount) {
    const fleetsim_fault faults[] = {
        {.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = kind, .amount = amount, .host = 1, .other = FLEETSIM_HEAD},
        {.at_ms = AT_MS + LASTS_MS, .lasts_ms = LASTS_MS, .kind = kind, .amount = amount, .host = FLEETSIM_HEAD, .other = 1},
    };
    return work_through(faults, 2) && fleetkit_world.faulted[kind] == 2u;
}

static void t_work_ends_once_through_a_cut_link(ctest_t *test) {
    CHECK(test, work_through_both_ways(FLEETSIM_LINK_CUT, 0));
    CHECK(test, fleetkit_world.fleet.net.counts.cut != 0);
    CHECK_EQ_U64(test, fleetkit_world.fleet.net.counts.lost, 0);
}

static void t_work_ends_once_through_a_link_that_loses(ctest_t *test) {
    CHECK(test, work_through_both_ways(FLEETSIM_LINK_LOSS, HALF));
    CHECK(test, fleetkit_world.fleet.net.counts.lost != 0);
}

static void t_work_ends_once_through_a_link_that_doubles(ctest_t *test) {
    CHECK(test, work_through_both_ways(FLEETSIM_LINK_DOUBLING, NETSIM_MILLION));
    CHECK(test, fleetkit_world.fleet.net.counts.doubled != 0);
}

static void t_work_ends_once_through_a_link_that_delays_and_reorders(ctest_t *test) {
    CHECK(test, work_through_both_ways(FLEETSIM_LINK_DELAY, DELAY_MS));
    CHECK(test, fleetkit_world.from[1].backwards != 0);
    CHECK_EQ_U64(test, fleetkit_world.from[2].backwards, 0);
}

static void t_work_ends_once_through_a_link_that_stalls(ctest_t *test) {
    const netsim_counts *counts = &fleetkit_world.fleet.net.counts;
    CHECK(test, work_through_both_ways(FLEETSIM_LINK_STALL, 0));
    CHECK(test, fleetkit_world.from[1].longest_silence_ms >= LASTS_MS);
    CHECK_EQ_U64(test, counts->sent, counts->delivered);
}

static void t_a_fault_of_a_link_works_in_one_direction_and_while_it_lasts(ctest_t *test) {
    const fleetsim_fault cut = {.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_LINK_CUT, .host = 1, .other = FLEETSIM_HEAD};
    uint32_t taken;
    uint32_t orders;
    CHECK(test, fleetkit_open_with(HOSTS, &cut, 1) && fleetkit_run(AT_MS / 1000));
    taken = fleetkit_world.from[1].taken;
    orders = fleetkit_world.from[1].orders;
    CHECK(test, fleetkit_run(LASTS_SECONDS - 1));
    CHECK_EQ_U64(test, fleetkit_world.from[1].taken, taken);
    CHECK(test, fleetkit_world.from[1].orders >= orders + (LASTS_SECONDS - 1) / 2);
    CHECK(test, fleetkit_run(4));
    CHECK(test, fleetkit_world.from[1].taken > taken);
}

static uint32_t begun_on(uint16_t host) {
    uint32_t begun = 0;
    for (uint32_t index = 0; index < fleetkit_world.try_count; index++) {
        if (fleetkit_world.tries[index].host == host) begun += fleetkit_world.tries[index].begun;
    }
    return begun;
}

static bool is_suspect_but_heard(uint16_t node) {
    return fleetkit_book()->nodes[node].health == NODEWORK_SUSPECT &&
           fleetkit_world.from[node].longest_silence_ms <= FLEETSIM_BEAT_MS + FLEETSIM_TURN_MS;
}

static bool work_comes_back_to(uint16_t node) {
    return fleetkit_run(20) && ask_jobs() && fleetkit_run(120) && begun_on(node) != 0 && fleetkit_each_job_ended_once();
}

static void t_a_node_that_does_not_hear_the_head_gets_no_work(ctest_t *test) {
    const fleetsim_fault cut = {.at_ms = AT_MS, .lasts_ms = LONG_MS, .kind = FLEETSIM_LINK_CUT, .host = FLEETSIM_HEAD, .other = 1};
    CHECK(test, fleetkit_open_with(HOSTS, &cut, 1) && fleetkit_run(16));
    CHECK(test, is_suspect_but_heard(1));
    CHECK(test, ask_jobs() && fleetkit_run(70));
    CHECK_EQ_U64(test, fleetkit_world.try_count, JOBS);
    CHECK_EQ_U64(test, begun_on(1), 0);
    CHECK(test, is_suspect_but_heard(1));
    CHECK(test, work_comes_back_to(1));
}

static bool lose_sight_of_the_node(bool exclusive) {
    const fleetsim_fault cuts[] = {
        {.at_ms = AT_MS + START_MS, .lasts_ms = LONG_MS, .kind = FLEETSIM_LINK_CUT, .host = FLEETSIM_HEAD, .other = 1},
        {.at_ms = AT_MS + START_MS, .lasts_ms = LONG_MS, .kind = FLEETSIM_LINK_CUT, .host = 1, .other = FLEETSIM_HEAD},
    };
    bool good = fleetkit_open_with(HOSTS, cuts, 2);
    fleetkit_world.exclusive = exclusive;
    good = good && fleetkit_run(5) && fleetkit_ask(WORK_MS, START_MS) && fleetkit_run(90);
    return good && fleetkit_book()->nodes[1].health == NODEWORK_AWAY && begun_on(1) == 1u;
}

static void t_an_exclusive_job_on_an_unreachable_node_is_not_doubled(ctest_t *test) {
    CHECK(test, lose_sight_of_the_node(true));
    CHECK_EQ_U64(test, fleetkit_world.jobs[0].results, 0);
    CHECK_EQ_U64(test, fleetkit_world.try_count, 1);
    CHECK(test, fleetkit_run(60));
    CHECK(test, fleetkit_each_job_ended_once() && fleetkit_is_empty());
}

static void t_a_pure_job_ends_elsewhere(ctest_t *test) {
    CHECK(test, lose_sight_of_the_node(false));
    CHECK_EQ_U64(test, fleetkit_world.jobs[0].results, 1);
    CHECK_EQ_U64(test, fleetkit_world.try_count, 2);
    CHECK_EQ_U64(test, begun_on(2), 1);
    CHECK(test, fleetkit_run(60));
    CHECK(test, fleetkit_work_is_done());
}

CTEST_SUITE("fleetsim_link",
    {"work_ends_once_through_a_cut_link", t_work_ends_once_through_a_cut_link},
    {"work_ends_once_through_a_link_that_loses", t_work_ends_once_through_a_link_that_loses},
    {"work_ends_once_through_a_link_that_doubles", t_work_ends_once_through_a_link_that_doubles},
    {"work_ends_once_through_a_link_that_delays_and_reorders", t_work_ends_once_through_a_link_that_delays_and_reorders},
    {"work_ends_once_through_a_link_that_stalls", t_work_ends_once_through_a_link_that_stalls},
    {"a_fault_of_a_link_works_in_one_direction_and_while_it_lasts", t_a_fault_of_a_link_works_in_one_direction_and_while_it_lasts},
    {"a_node_that_does_not_hear_the_head_gets_no_work", t_a_node_that_does_not_hear_the_head_gets_no_work},
    {"an_exclusive_job_on_an_unreachable_node_is_not_doubled", t_an_exclusive_job_on_an_unreachable_node_is_not_doubled},
    {"a_pure_job_ends_elsewhere", t_a_pure_job_ends_elsewhere})
