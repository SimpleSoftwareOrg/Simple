#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/fleetsim/tests/fleetkit.h"

enum { JOBS = 40, HOSTS = 4, SEED = 904, OTHER_SEED = 905, WORK_MS = 4000, WORK_SPAN_MS = 30000, START_MS = 1700, START_SPAN_MS = 60000,
       RUN_SECONDS = 900, SILENT_SECONDS = 60, SECOND_MS = 1000, SILENT_BEATS = 31 };

static bool run_forty_jobs(uint64_t seed) {
    bool good = fleetkit_open(seed, HOSTS);
    for (uint32_t index = 0; index < JOBS; index++) {
        good = good && fleetkit_ask(WORK_MS + index * WORK_MS % WORK_SPAN_MS, index * START_MS % START_SPAN_MS);
    }
    return good && fleetkit_run(RUN_SECONDS);
}

static void t_forty_jobs_on_three_nodes_all_end_once(ctest_t *test) {
    CHECK(test, run_forty_jobs(SEED));
    CHECK_EQ_U64(test, fleetkit_begun(), JOBS);
    CHECK(test, fleetkit_each_job_ended_once());
    CHECK(test, fleetkit_is_empty());
    CHECK_EQ_U64(test, fleetkit_world.fleet.stops, 0);
    CHECK_EQ_U64(test, fleetkit_world.late_frames, 0);
    CHECK_EQ_U64(test, fleetkit_world.fleet.net.counts.no_room, 0);
}

static void t_two_runs_of_one_seed_have_the_same_trace(ctest_t *test) {
    uint64_t first;
    CHECK(test, run_forty_jobs(SEED));
    first = fleetkit_world.fleet.trace;
    CHECK(test, run_forty_jobs(SEED));
    CHECK_EQ_U64(test, fleetkit_world.fleet.trace, first);
}

static void t_another_seed_has_another_trace(ctest_t *test) {
    uint64_t first;
    CHECK(test, run_forty_jobs(SEED));
    first = fleetkit_world.fleet.trace;
    CHECK(test, run_forty_jobs(OTHER_SEED));
    CHECK(test, fleetkit_world.fleet.trace != first);
}

static uint64_t trace_with_result(uint64_t digest) {
    const bool good = fleetkit_open(SEED, HOSTS) && fleetkit_ask(WORK_MS, 0);
    fleetkit_world.scripts[0].digest = digest;
    return good && fleetkit_run(SILENT_SECONDS) && fleetkit_world.jobs[0].digest == digest ? fleetkit_world.fleet.trace : 0;
}

static void t_another_result_gives_another_trace(ctest_t *test) {
    const uint64_t first = trace_with_result(1);
    const uint64_t second = trace_with_result(2);
    CHECK(test, first != 0 && second != 0);
    CHECK(test, first != second);
}

static void t_a_silent_fleet_still_turns_the_head_every_second(ctest_t *test) {
    CHECK(test, fleetkit_open(SEED, HOSTS));
    for (uint16_t host = 1; host < HOSTS; host++) fleetsim_kill(&fleetkit_world.fleet, host);
    CHECK(test, fleetkit_run(SILENT_SECONDS));
    CHECK(test, fleetkit_world.turns >= SILENT_SECONDS);
    CHECK(test, fleetkit_world.longest_gap_ms <= SECOND_MS);
    CHECK_EQ_U64(test, fleetkit_world.sent_to_first, SILENT_BEATS);
}

static void t_a_fleet_has_two_to_24_hosts(ctest_t *test) {
    CHECK(test, !fleetkit_open(SEED, 1));
    CHECK(test, !fleetkit_open(SEED, FLEETSIM_HOSTS + 1));
    CHECK(test, fleetkit_open(SEED, FLEETSIM_HOSTS));
    CHECK(test, fleetkit_ask(WORK_MS, 0));
    CHECK(test, fleetkit_run(SILENT_SECONDS));
    CHECK(test, fleetkit_each_job_ended_once());
    for (uint16_t node = 1; node < FLEETSIM_HOSTS; node++) CHECK_EQ_U64(test, fleetkit_book()->nodes[node].health, NODEWORK_HEALTHY);
}

static void t_a_run_without_room_on_the_network_says_so(ctest_t *test) {
    netsim_frame *frame = &fleetkit_world.forged;
    CHECK(test, fleetkit_open(SEED, HOSTS));
    CHECK(test, fleetkit_run(1));
    frame->path = (netsim_path){1, 2};
    frame->len = 1;
    for (uint32_t index = 0; index <= NETSIM_FRAMES; index++) (void)netsim_send(&fleetkit_world.fleet.net, frame, fleetkit_world.fleet.world_ms);
    CHECK(test, !fleetkit_run(1));
}

CTEST_SUITE("fleetsim_run",
    {"forty_jobs_on_three_nodes_all_end_once", t_forty_jobs_on_three_nodes_all_end_once},
    {"two_runs_of_one_seed_have_the_same_trace", t_two_runs_of_one_seed_have_the_same_trace},
    {"another_seed_has_another_trace", t_another_seed_has_another_trace},
    {"another_result_gives_another_trace", t_another_result_gives_another_trace},
    {"a_silent_fleet_still_turns_the_head_every_second", t_a_silent_fleet_still_turns_the_head_every_second},
    {"a_fleet_has_two_to_24_hosts", t_a_fleet_has_two_to_24_hosts},
    {"a_run_without_room_on_the_network_says_so", t_a_run_without_room_on_the_network_says_so})
