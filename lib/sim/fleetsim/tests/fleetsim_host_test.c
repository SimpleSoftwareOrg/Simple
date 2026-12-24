#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/fleetsim/tests/fleetkit.h"

enum { HOSTS = 5, JOBS = 8, WORK_MS = 15000, START_MS = 2500, AT_MS = 12000, LASTS_MS = 25000, SLOW_START_MS = 40000,
       JUMP_MS = 7200000, SECOND_MS = 1000, BEFORE_SECONDS = 11 };

static uint64_t boot_before;

static bool ask_jobs(void) {
    bool good = true;
    for (uint32_t job = 0; job < JOBS; job++) good = fleetkit_ask(WORK_MS + job * START_MS, job * START_MS) && good;
    return good;
}

static bool work_through(const fleetsim_fault *fault) {
    bool good = fleetkit_open_with(HOSTS, fault, 1) && fleetkit_run(5) && ask_jobs() && fleetkit_run(BEFORE_SECONDS - 5);
    boot_before = fleetkit_world.fleet.machines[fault->host].boot;
    good = good && fleetkit_run(600) && fleetkit_world.faulted[fault->kind] == 1u;
    return good && fleetkit_work_is_done() && fleetkit_world.impossible_acts == 0;
}

static bool boot_is_the_same(uint16_t host) {
    return fleetkit_world.fleet.machines[host].boot == boot_before;
}

static bool came_back(uint16_t host) {
    return fleetkit_world.from[host].stopped == 1u && fleetkit_world.from[host].opened == 2u;
}

static void t_work_ends_once_when_the_head_is_killed(ctest_t *test) {
    CHECK(test, work_through(&(fleetsim_fault){.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_PROCESS_KILL}));
    CHECK(test, came_back(FLEETSIM_HEAD) && boot_is_the_same(FLEETSIM_HEAD));
    CHECK(test, fleetkit_world.longest_gap_ms >= LASTS_MS);
    CHECK_EQ_U64(test, fleetkit_begun(), JOBS);
}

static void t_work_ends_once_when_a_node_process_is_killed(ctest_t *test) {
    CHECK(test, work_through(&(fleetsim_fault){.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_PROCESS_KILL, .host = 1}));
    CHECK(test, came_back(1) && boot_is_the_same(1));
    CHECK(test, fleetkit_world.from[1].longest_silence_ms >= LASTS_MS);
    CHECK_EQ_U64(test, fleetkit_begun(), JOBS);
}

static void t_work_ends_once_when_a_node_machine_crashes(ctest_t *test) {
    CHECK(test, work_through(&(fleetsim_fault){.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_MACHINE_CRASH, .host = 1}));
    CHECK(test, came_back(1) && !boot_is_the_same(1));
    CHECK(test, fleetkit_world.from[1].longest_silence_ms >= LASTS_MS);
    CHECK(test, fleetkit_begun() > JOBS);
}

static void t_work_ends_once_when_the_machine_of_the_head_crashes(ctest_t *test) {
    CHECK(test, work_through(&(fleetsim_fault){.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = FLEETSIM_MACHINE_CRASH}));
    CHECK(test, came_back(FLEETSIM_HEAD) && !boot_is_the_same(FLEETSIM_HEAD));
    CHECK(test, fleetkit_world.longest_gap_ms >= LASTS_MS);
    CHECK_EQ_U64(test, fleetkit_begun(), JOBS);
}

static void t_work_ends_once_through_a_stall_of_a_machine(ctest_t *test) {
    for (uint32_t lasts_ms = FLEETSIM_STALL_LEAST_MS; lasts_ms <= FLEETSIM_STALL_MOST_MS; lasts_ms += FLEETSIM_STALL_MOST_MS - SECOND_MS) {
        CHECK(test, work_through(&(fleetsim_fault){.at_ms = AT_MS, .lasts_ms = lasts_ms, .kind = FLEETSIM_MACHINE_STALL}));
        CHECK(test, fleetkit_world.longest_gap_ms >= lasts_ms);
        CHECK(test, work_through(&(fleetsim_fault){.at_ms = AT_MS, .lasts_ms = lasts_ms, .kind = FLEETSIM_MACHINE_STALL, .host = 1}));
        CHECK(test, fleetkit_world.from[1].longest_silence_ms >= lasts_ms);
        CHECK_EQ_U64(test, fleetkit_world.from[1].stopped, 0);
        CHECK_EQ_U64(test, fleetkit_begun(), JOBS);
    }
}

static int64_t wall_ahead_sec(uint16_t host) {
    ports_wall_time_t here = {0};
    ports_wall_time_t there = {0};
    (void)simclock_wall_now(&fleetkit_world.fleet.machines[host].clock, &here);
    (void)simclock_wall_now(&fleetkit_world.fleet.machines[HOSTS - 1].clock, &there);
    return here.sec - there.sec;
}

static void t_work_ends_once_through_a_jump_of_a_wall_clock(ctest_t *test) {
    for (uint16_t host = 0; host < 2; host++) {
        CHECK(test, work_through(&(fleetsim_fault){.at_ms = AT_MS, .kind = FLEETSIM_WALL_JUMP, .amount = JUMP_MS, .host = host}));
        CHECK_EQ_I64(test, wall_ahead_sec(host), JUMP_MS / SECOND_MS);
        CHECK(test, work_through(&(fleetsim_fault){.at_ms = AT_MS, .kind = FLEETSIM_WALL_JUMP, .amount = -JUMP_MS, .host = host}));
        CHECK_EQ_I64(test, wall_ahead_sec(host), -JUMP_MS / SECOND_MS);
        CHECK_EQ_U64(test, fleetkit_begun(), JOBS);
        CHECK(test, boot_is_the_same(host));
    }
}

static bool stop_while_a_box_is_starting(fleetsim_fault_kind kind) {
    const fleetsim_fault fault = {.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = kind, .host = 1};
    bool good = fleetkit_open_with(HOSTS, &fault, 1) && fleetkit_run(5) && fleetkit_ask(WORK_MS, SLOW_START_MS) && fleetkit_run(8);
    good = good && fleetkit_begun() == 0 && fleetkit_world.from[1].stopped == 1u;
    return good && fleetkit_run(120) && fleetkit_each_job_ended_once() && fleetkit_is_empty();
}

static void t_a_node_killed_while_a_box_is_starting_starts_it_once(ctest_t *test) {
    CHECK(test, stop_while_a_box_is_starting(FLEETSIM_PROCESS_KILL));
    CHECK(test, fleetkit_world.tries[0].begun_ms - fleetkit_world.tries[0].ordered_ms <= SLOW_START_MS);
    CHECK(test, stop_while_a_box_is_starting(FLEETSIM_MACHINE_CRASH));
    CHECK(test, fleetkit_world.tries[0].begun_ms >= AT_MS + LASTS_MS + SLOW_START_MS);
}

CTEST_SUITE("fleetsim_host",
    {"work_ends_once_when_the_head_is_killed", t_work_ends_once_when_the_head_is_killed},
    {"work_ends_once_when_a_node_process_is_killed", t_work_ends_once_when_a_node_process_is_killed},
    {"work_ends_once_when_a_node_machine_crashes", t_work_ends_once_when_a_node_machine_crashes},
    {"work_ends_once_when_the_machine_of_the_head_crashes", t_work_ends_once_when_the_machine_of_the_head_crashes},
    {"work_ends_once_through_a_stall_of_a_machine", t_work_ends_once_through_a_stall_of_a_machine},
    {"work_ends_once_through_a_jump_of_a_wall_clock", t_work_ends_once_through_a_jump_of_a_wall_clock},
    {"a_node_killed_while_a_box_is_starting_starts_it_once", t_a_node_killed_while_a_box_is_starting_starts_it_once})
