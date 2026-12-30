#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/fleetsim/tests/fleetkit.h"

enum { HOSTS = 4, WORK_MS = 12000, START_MS = 3000, AT_MS = 5001, ASKS_MS = 5000, LASTS_MS = 40000, STEPS_MOST = 60,
       STEPS_OF_A_NODE = 12, STEPS_OF_A_COMMIT = 4, STEPS_OF_A_BOX = 8, BOX_BEGINS_MS = 7000, BOX_RUNS_MS = 9000, SHORT_MS = 2000 };

static fleetsim_fault at_step(fleetsim_fault_kind kind, uint16_t host, uint32_t step) {
    return (fleetsim_fault){.at_ms = AT_MS, .lasts_ms = LASTS_MS, .kind = kind, .amount = (int32_t)step, .host = host};
}

static bool dies_at(fleetsim_fault_kind kind, uint16_t host, uint32_t step) {
    const fleetsim_fault fault = at_step(kind, host, step);
    const uint64_t boot = fleetkit_open_with(HOSTS, &fault, 1) ? fleetkit_world.fleet.machines[host].boot : 0;
    const bool good = fleetkit_run(5) && fleetkit_ask(WORK_MS, START_MS) && fleetkit_run(300);
    const uint32_t hits = fleetkit_world.faulted[kind];
    const bool same_boot = fleetkit_world.fleet.machines[host].boot == boot;
    return good && fleetkit_world.from[host].stopped == hits && fleetkit_world.from[host].opened == hits + 1u &&
           same_boot == (hits == 0 || kind == FLEETSIM_PROCESS_KILL) && fleetkit_world.fleet.stops == 0;
}

static uint32_t die_at_each_step(ctest_t *test, fleetsim_fault_kind kind, uint16_t host) {
    uint32_t step = 0;
    do {
        step++;
        CHECK(test, dies_at(kind, host, step));
        CHECK(test, fleetkit_work_is_done());
    } while (fleetkit_world.faulted[kind] != 0 && step < STEPS_MOST);
    return step - 1u;
}

static void t_a_node_process_dies_at_any_step(ctest_t *test) {
    const uint32_t steps = die_at_each_step(test, FLEETSIM_PROCESS_KILL, 1);
    CHECK(test, steps >= STEPS_OF_A_NODE && steps < STEPS_OF_A_NODE + STEPS_OF_A_BOX);
}

static void t_a_node_machine_crashes_at_any_step(ctest_t *test) {
    const uint32_t steps = die_at_each_step(test, FLEETSIM_MACHINE_CRASH, 1);
    CHECK(test, steps >= STEPS_OF_A_NODE + STEPS_OF_A_BOX && steps < STEPS_MOST - 1);
}

static void t_a_head_dies_at_any_step(ctest_t *test) {
    const uint32_t steps = die_at_each_step(test, FLEETSIM_PROCESS_KILL, FLEETSIM_HEAD);
    CHECK(test, steps >= STEPS_OF_A_NODE && steps < STEPS_MOST - 1);
}

static void t_a_head_machine_crashes_at_any_step(ctest_t *test) {
    const uint32_t steps = die_at_each_step(test, FLEETSIM_MACHINE_CRASH, FLEETSIM_HEAD);
    CHECK(test, steps >= STEPS_OF_A_NODE && steps < STEPS_MOST - 1);
}

static uint32_t begun_after_a_death_in_ask(uint32_t step) {
    const fleetsim_fault fault = {.at_ms = ASKS_MS, .lasts_ms = SHORT_MS, .kind = FLEETSIM_PROCESS_KILL, .amount = (int32_t)step};
    const bool good = fleetkit_open_with(HOSTS, &fault, 1) && fleetkit_run(5) && !fleetkit_ask(WORK_MS, START_MS);
    return good && !fleetkit_world.fleet.head.up && fleetkit_run(120) && fleetkit_world.fleet.stops == 0 ? fleetkit_begun() : UINT32_MAX;
}

static void t_a_head_that_dies_in_ask_may_have_stored_the_job(ctest_t *test) {
    for (uint32_t step = 1; step < STEPS_OF_A_COMMIT; step++) CHECK_EQ_U64(test, begun_after_a_death_in_ask(step), 0);
    CHECK_EQ_U64(test, begun_after_a_death_in_ask(STEPS_OF_A_COMMIT), 1);
}

static uint32_t hits_while_the_box_begins(fleetsim_fault_kind kind) {
    const fleetsim_fault fault = {.at_ms = BOX_BEGINS_MS, .lasts_ms = SHORT_MS, .kind = kind, .amount = 1, .host = 1};
    const bool good = fleetkit_open_with(HOSTS, &fault, 1) && fleetkit_run(5) && fleetkit_ask(WORK_MS, START_MS) && fleetkit_run(3);
    return good ? fleetkit_world.faulted[kind] : UINT32_MAX;
}

static void t_a_write_of_a_box_is_no_step_of_the_node_process(ctest_t *test) {
    CHECK_EQ_U64(test, hits_while_the_box_begins(FLEETSIM_PROCESS_KILL), 0);
    CHECK(test, fleetkit_run(2));
    CHECK_EQ_U64(test, fleetkit_begun(), 1);
    CHECK_EQ_U64(test, hits_while_the_box_begins(FLEETSIM_MACHINE_CRASH), 0);
    CHECK(test, fleetkit_run(1));
    CHECK_EQ_U64(test, fleetkit_world.faulted[FLEETSIM_MACHINE_CRASH], 1);
    CHECK_EQ_U64(test, fleetkit_begun(), 0);
}

static void t_the_end_of_a_box_the_node_stops_is_no_step_of_the_process(ctest_t *test) {
    const fleetsim_fault fault = {.at_ms = BOX_RUNS_MS, .lasts_ms = SHORT_MS, .kind = FLEETSIM_PROCESS_KILL, .amount = 1, .host = 1};
    CHECK(test, fleetkit_open_with(HOSTS, &fault, 1) && fleetkit_run(5) && fleetkit_ask(WORK_MS, START_MS) && fleetkit_run(5));
    fleetkit_forge_stop(1, fleetkit_world.tries[0].seq);
    CHECK(test, fleetsim_run_to(&fleetkit_world.fleet, fleetkit_world.fleet.world_ms + 25));
    CHECK_EQ_U64(test, fleetkit_world.tries[0].ended, 1);
    CHECK_EQ_U64(test, fleetkit_world.from[1].stopped, 0);
    CHECK(test, fleetkit_run(120) && fleetkit_each_job_has_its_result());
}

CTEST_SUITE("fleetsim_step",
    {"a_node_process_dies_at_any_step_and_nothing_starts_twice", t_a_node_process_dies_at_any_step},
    {"a_node_crashes_at_any_step_and_nothing_starts_twice", t_a_node_machine_crashes_at_any_step},
    {"a_head_dies_at_any_step_and_nothing_starts_twice", t_a_head_dies_at_any_step},
    {"a_head_machine_crashes_at_any_step_and_nothing_starts_twice", t_a_head_machine_crashes_at_any_step},
    {"a_head_that_dies_in_ask_may_have_stored_the_job", t_a_head_that_dies_in_ask_may_have_stored_the_job},
    {"a_write_of_a_box_is_no_step_of_the_node_process", t_a_write_of_a_box_is_no_step_of_the_node_process},
    {"the_end_of_a_box_the_node_stops_is_no_step_of_the_process", t_the_end_of_a_box_the_node_stops_is_no_step_of_the_process})
