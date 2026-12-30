#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/fleetsim/tests/fleetkit.h"

enum { SEED = 904, WORK_MS = 5000, START_MS = 3000, STALL_MS = 9000, STALL_SECONDS = 8, OPEN_STEPS = 6, BEGIN_STEPS = 8, BOX_STEPS = 12 };

static bool dies_at(uint16_t host, uint64_t step) {
    return simfs_fault(&fleetkit_world.fleet.machines[host].disk, &(simfs_fault_t){SIMFS_FAULT_DIE, step});
}

static void t_a_head_whose_disk_dies_while_it_opens_starts_again(ctest_t *test) {
    fleetsim *fleet = &fleetkit_world.fleet;
    for (uint64_t step = 1; step <= OPEN_STEPS; step++) {
        CHECK(test, fleetkit_open(SEED, 2) && fleetkit_run(5));
        fleetsim_kill(fleet, FLEETSIM_HEAD);
        CHECK(test, dies_at(FLEETSIM_HEAD, step));
        CHECK(test, !fleetsim_start(fleet, FLEETSIM_HEAD));
        CHECK_EQ_U64(test, fleet->stops, 1);
        CHECK(test, fleetkit_revive(FLEETSIM_HEAD));
        CHECK(test, fleetkit_ask(WORK_MS, START_MS) && fleetkit_run(60) && fleetkit_each_job_ended_once());
    }
}

static void t_a_node_whose_disk_dies_while_it_opens_counts_and_starts_again(ctest_t *test) {
    fleetsim *fleet = &fleetkit_world.fleet;
    CHECK(test, fleetkit_open(SEED, 2) && fleetkit_run(5));
    fleetsim_kill(fleet, 1);
    CHECK(test, dies_at(1, 1));
    CHECK(test, !fleetsim_start(fleet, 1));
    CHECK_EQ_U64(test, fleet->stops, 1);
    CHECK(test, fleetkit_revive(1));
    CHECK(test, fleetkit_ask(WORK_MS, START_MS) && fleetkit_run(60) && fleetkit_each_job_ended_once());
}

static bool node_stopped_once(void) {
    return !fleetkit_world.fleet.nodes[1].up && fleetkit_world.fleet.stops == 1u;
}

static bool node_loses_its_disk(uint64_t step) {
    return fleetkit_open(SEED, 2) && fleetkit_run(5) && dies_at(1, step) && fleetkit_ask(WORK_MS, START_MS) && fleetkit_run(20);
}

static void t_a_node_stops_when_its_disk_dies_in_its_own_write_or_a_box_s(ctest_t *test) {
    for (uint64_t step = 1; step <= BOX_STEPS; step++) {
        CHECK(test, node_loses_its_disk(step));
        CHECK_EQ_U64(test, fleetkit_begun(), step > BEGIN_STEPS);
        CHECK(test, node_stopped_once());
        CHECK(test, fleetkit_revive(1) && fleetkit_run(120));
        CHECK_EQ_U64(test, fleetkit_world.jobs[0].results, 1);
    }
}

static bool one_write_of_the_node_fails(void) {
    const simfs_fault_t fault = {SIMFS_FAULT_FSYNC_IO, 1};
    return fleetkit_open(SEED, 2) && fleetkit_run(5) && simfs_fault(&fleetkit_world.fleet.machines[1].disk, &fault) &&
           fleetkit_ask(WORK_MS, START_MS) && fleetkit_run(3);
}

static void t_a_node_stops_when_one_write_of_its_own_fails(ctest_t *test) {
    CHECK(test, one_write_of_the_node_fails());
    CHECK(test, machinesim_runs(&fleetkit_world.fleet.machines[1]));
    CHECK(test, node_stopped_once());
    CHECK(test, fleetsim_start(&fleetkit_world.fleet, 1));
    CHECK(test, fleetkit_run(60) && fleetkit_each_job_ended_once());
}

static void t_a_frame_for_a_process_that_is_down_is_lost(ctest_t *test) {
    for (uint16_t host = 0; host < 2; host++) {
        CHECK(test, fleetkit_open(SEED, 2) && fleetkit_run(5));
        CHECK_EQ_U64(test, fleetkit_world.missed, 0);
        fleetsim_kill(&fleetkit_world.fleet, host);
        CHECK(test, fleetkit_run(5));
        CHECK(test, fleetkit_world.missed != 0);
        CHECK_EQ_U64(test, fleetkit_world.impossible_acts, 0);
    }
}

static void t_a_stalled_machine_takes_no_frame_and_has_no_turn(ctest_t *test) {
    fleetsim *fleet = &fleetkit_world.fleet;
    for (uint16_t host = 0; host < 2; host++) {
        CHECK(test, fleetkit_open(SEED, 3) && fleetkit_run(5));
        machinesim_stall(&fleet->machines[host], fleet->world_ms + STALL_MS);
        CHECK(test, fleetkit_run(STALL_SECONDS));
        CHECK(test, fleetkit_world.missed != 0);
        CHECK_EQ_U64(test, fleetkit_world.impossible_acts, 0);
        CHECK(test, fleetkit_run(2) && fleetkit_ask(WORK_MS, START_MS) && fleetkit_run(60) && fleetkit_each_job_ended_once());
        CHECK_EQ_U64(test, fleet->stops, 0);
    }
}

static bool make_all_due_when_the_box_begins(void) {
    fleetsim *fleet = &fleetkit_world.fleet;
    const netsim_path path = {FLEETSIM_HEAD, 1};
    const uint32_t delay_ms = (uint32_t)(boxsim_next_ms(&fleet->nodes[1].boxes) - fleet->nodes[1].box_ms);
    netsim_frame *frame = &fleetkit_world.forged;
    frame->path = path;
    frame->len = 1;
    fleetkit_world.order_at_ms = fleet->world_ms + delay_ms;
    fleet->head.turn_at_ms = fleetkit_world.order_at_ms;
    fleet->head.beat_at_ms = fleetkit_world.order_at_ms;
    return netsim_link_set(&fleet->net, path, &(netsim_link){.least_ms = delay_ms, .most_ms = delay_ms}, fleet->world_ms) &&
           netsim_send(&fleet->net, frame, fleet->world_ms) == NETSIM_OK;
}

static void t_a_round_goes_frames_boxes_nodes_head(ctest_t *test) {
    static const fleetsim_what order[FLEETKIT_ORDER] = {FLEETSIM_TAKEN, FLEETSIM_BEGAN, FLEETSIM_SENT, FLEETSIM_TURNED};
    CHECK(test, fleetkit_open(SEED, 2) && fleetkit_run(10) && fleetkit_ask(WORK_MS, START_MS) && fleetkit_run(2));
    CHECK(test, make_all_due_when_the_box_begins());
    CHECK(test, fleetkit_run(2));
    CHECK_EQ_U64(test, fleetkit_world.order_count, FLEETKIT_ORDER);
    for (uint32_t index = 0; index < FLEETKIT_ORDER; index++) CHECK_EQ_U64(test, fleetkit_world.order[index], order[index]);
}

static void t_a_no_of_a_node_reaches_the_head_and_the_job_starts_anew(ctest_t *test) {
    CHECK(test, fleetkit_open(SEED, 2) && fleetkit_run(10) && fleetkit_ask(WORK_MS, START_MS) && fleetkit_run(1));
    fleetkit_forge_stop(1, fleetkit_world.tries[0].seq);
    CHECK(test, fleetkit_run(60));
    CHECK_EQ_U64(test, fleetkit_world.try_count, 2);
    CHECK_EQ_U64(test, fleetkit_world.tries[0].begun, 0);
    CHECK_EQ_U64(test, fleetkit_world.tries[1].begun, 1);
    CHECK_EQ_U64(test, fleetkit_world.jobs[0].results, 1);
}

static bool fail_end_rename(uint16_t host) {
    return simfs_fault(&fleetkit_world.fleet.machines[host].disk, &(simfs_fault_t){SIMFS_FAULT_RENAME_IO, 1});
}

static void t_a_failed_end_file_write_is_counted(ctest_t *test) {
    fleetsim *fleet = &fleetkit_world.fleet;
    CHECK(test, fleetkit_open(SEED, 2) && fleetkit_run(5) && fleetkit_ask(WORK_MS, START_MS) && fleetkit_run(4));
    CHECK_EQ_U64(test, fleetkit_begun(), 1);
    CHECK_EQ_U64(test, fleetkit_world.tries[0].ended, 0);
    CHECK(test, fail_end_rename(1));
    CHECK(test, fleetkit_run(10));
    CHECK_EQ_U64(test, fleetkit_world.tries[0].ended, 1);
    CHECK_EQ_U64(test, fleet->lost_ends, 1);
    CHECK_EQ_U64(test, fleet->stops, 0);
}

static void t_a_refused_send_from_the_head_is_counted(ctest_t *test) {
    fleetsim *fleet = &fleetkit_world.fleet;
    const nodework_want bad = {.key = {.seq = 1, .cluster = FLEETKIT_CLUSTER, .epoch = NODEBOOK_EPOCH},
                               .node = 2, .verb = NODEWORK_STOP};
    evhost_delivery delivery;
    CHECK(test, fleetkit_open(SEED, 2) && fleetkit_run(1));
    delivery = (evhost_delivery){.system = fleet->setup.kinds.system,
                                 .head = {.kind = fleet->setup.kinds.want, .len = sizeof bad},
                                 .payload = (const unsigned char *)&bad};
    CHECK_EQ_U64(test, fleet->refused_sends, 0);
    CHECK(test, fleet->head.core.config.outlet.deliver(&fleet->head.core.config.outlet, &delivery));
    CHECK_EQ_U64(test, fleet->refused_sends, 1);
}

CTEST_SUITE("fleetsim_rules",
    {"a_head_whose_disk_dies_while_it_opens_starts_again", t_a_head_whose_disk_dies_while_it_opens_starts_again},
    {"a_node_whose_disk_dies_while_it_opens_counts_and_starts_again", t_a_node_whose_disk_dies_while_it_opens_counts_and_starts_again},
    {"a_node_stops_when_its_disk_dies_in_its_own_write_or_a_box_s", t_a_node_stops_when_its_disk_dies_in_its_own_write_or_a_box_s},
    {"a_node_stops_when_one_write_of_its_own_fails", t_a_node_stops_when_one_write_of_its_own_fails},
    {"a_failed_end_file_write_is_counted", t_a_failed_end_file_write_is_counted},
    {"a_refused_send_from_the_head_is_counted", t_a_refused_send_from_the_head_is_counted},
    {"a_frame_for_a_process_that_is_down_is_lost", t_a_frame_for_a_process_that_is_down_is_lost},
    {"a_stalled_machine_takes_no_frame_and_has_no_turn", t_a_stalled_machine_takes_no_frame_and_has_no_turn},
    {"a_round_goes_frames_boxes_nodes_head", t_a_round_goes_frames_boxes_nodes_head},
    {"a_no_of_a_node_reaches_the_head_and_the_job_starts_anew", t_a_no_of_a_node_reaches_the_head_and_the_job_starts_anew})
