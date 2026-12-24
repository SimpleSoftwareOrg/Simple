#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/sim/fleetsim/tests/fleetkit.h"

enum { SEED = 904, WORK_MS = 20000, START_MS = 3000, COMMIT_STEPS = 4, RESTARTS = 3, JOBS_A_ROUND = 6, MORE_THAN_THE_INBOX = FLEETKIT_INBOX + 3 };

static bool head_dies_at(uint64_t step, bool forges) {
    fleetkit *kit = &fleetkit_world;
    bool good = fleetkit_open(SEED, 3);
    kit->forges = forges;
    kit->die_at_step = step;
    good = good && fleetkit_ask(WORK_MS, START_MS) && fleetkit_run(60);
    good = good && kit->die_at_step == 0 && kit->fleet.stops == 1u && !kit->fleet.head.up;
    return good && fleetkit_revive(FLEETSIM_HEAD) && fleetkit_run(120);
}

static void t_a_head_killed_before_its_commit_gets_the_result_again(ctest_t *test) {
    for (uint64_t step = 1; step <= COMMIT_STEPS; step++) {
        CHECK(test, head_dies_at(step, false));
        CHECK_EQ_U64(test, fleetkit_begun(), 1);
        CHECK(test, fleetkit_each_job_ended_once());
        CHECK(test, fleetkit_is_empty());
    }
}

static void t_a_forged_forget_loses_the_result_of_that_head(ctest_t *test) {
    CHECK(test, head_dies_at(1, true));
    CHECK_EQ_U64(test, fleetkit_begun(), 2);
    CHECK(test, !fleetkit_each_job_ended_once());
}

static void t_a_node_stored_as_away_gets_work_after_a_head_restart(ctest_t *test) {
    CHECK(test, fleetkit_open(SEED, 2));
    fleetsim_kill(&fleetkit_world.fleet, 1);
    CHECK(test, fleetkit_run(70));
    CHECK_EQ_U64(test, fleetkit_book()->nodes[1].health, NODEWORK_AWAY);
    fleetsim_kill(&fleetkit_world.fleet, FLEETSIM_HEAD);
    CHECK(test, fleetsim_start(&fleetkit_world.fleet, 1));
    CHECK(test, fleetsim_start(&fleetkit_world.fleet, FLEETSIM_HEAD));
    CHECK(test, fleetkit_ask(WORK_MS, START_MS));
    CHECK_EQ_U64(test, fleetkit_book()->nodes[1].health, NODEWORK_SUSPECT);
    CHECK(test, fleetkit_run(60));
    CHECK_EQ_U64(test, fleetkit_book()->nodes[1].health, NODEWORK_HEALTHY);
    CHECK(test, fleetkit_each_job_ended_once());
}

static bool work_and_restart_the_head(void) {
    bool good = true;
    for (uint32_t job = 0; job < JOBS_A_ROUND; job++) good = fleetkit_ask(WORK_MS * (job + 1u), START_MS * job) && good;
    return good && fleetkit_run(10) && fleetkit_restart(FLEETSIM_HEAD) && fleetkit_run(5);
}

static bool the_fleet_runs_empty(void) {
    return fleetsim_start(&fleetkit_world.fleet, FLEETSIM_HEAD) && fleetkit_run(300) && fleetkit_each_job_ended_once() &&
           fleetkit_is_empty();
}

static void t_the_head_folds_its_log_again_to_the_same_state(ctest_t *test) {
    CHECK(test, fleetkit_open(SEED, 4));
    for (uint32_t restart = 0; restart < RESTARTS; restart++) CHECK(test, work_and_restart_the_head());
    CHECK_EQ_U64(test, evhost_starts(&fleetkit_world.fleet.head.core), RESTARTS + 1);
    CHECK(test, !fleetkit_is_empty() && fleetkit_folds_same());
    CHECK(test, the_fleet_runs_empty());
    CHECK(test, fleetkit_folds_same());
}

static void t_a_box_lives_on_while_its_node_process_is_down(ctest_t *test) {
    CHECK(test, fleetkit_open(SEED, 2));
    CHECK(test, fleetkit_ask(WORK_MS, START_MS));
    CHECK(test, fleetkit_run(8));
    CHECK_EQ_U64(test, fleetkit_boot_of_box(1, fleetkit_world.tries[0].seq), fleetkit_world.fleet.machines[1].boot);
    fleetsim_kill(&fleetkit_world.fleet, 1);
    CHECK(test, fleetkit_run(20));
    CHECK_EQ_U64(test, fleetkit_world.tries[0].ended, 1);
    CHECK_EQ_U64(test, fleetkit_world.jobs[0].closed, 0);
    CHECK(test, fleetsim_start(&fleetkit_world.fleet, 1));
    CHECK(test, !fleetsim_start(&fleetkit_world.fleet, 1));
    CHECK(test, fleetkit_run(20));
    CHECK(test, fleetkit_each_job_ended_once());
}

static void t_a_job_needs_a_head_that_runs(ctest_t *test) {
    fleetsim *fleet = &fleetkit_world.fleet;
    CHECK(test, fleetkit_open(SEED, 2));
    fleetsim_kill(fleet, FLEETSIM_HEAD);
    CHECK(test, !fleetkit_ask(WORK_MS, START_MS));
    CHECK_EQ_U64(test, fleet->stops, 0);
    CHECK(test, fleetsim_start(fleet, FLEETSIM_HEAD));
    machinesim_stall(&fleet->machines[FLEETSIM_HEAD], fleet->world_ms + START_MS);
    CHECK(test, !fleetkit_ask(WORK_MS, START_MS));
    CHECK(test, fleetkit_run(4));
    CHECK(test, fleetkit_ask(WORK_MS, START_MS));
}

static void t_more_changes_of_health_than_the_inbox_holds_are_stored(ctest_t *test) {
    CHECK(test, fleetkit_open(SEED, MORE_THAN_THE_INBOX + 1));
    CHECK(test, fleetkit_run(10));
    for (uint16_t node = 1; node <= MORE_THAN_THE_INBOX; node++) {
        CHECK_EQ_U64(test, fleetkit_book()->nodes[node].health, NODEWORK_HEALTHY);
        fleetsim_kill(&fleetkit_world.fleet, node);
    }
    CHECK(test, fleetkit_run(70));
    CHECK_EQ_U64(test, fleetkit_world.fleet.stops, 0);
    for (uint16_t node = 1; node <= MORE_THAN_THE_INBOX; node++) CHECK_EQ_U64(test, fleetkit_book()->nodes[node].health, NODEWORK_AWAY);
}

CTEST_SUITE("fleetsim_restart",
    {"a_head_killed_before_its_commit_gets_the_result_again", t_a_head_killed_before_its_commit_gets_the_result_again},
    {"a_forged_forget_loses_the_result_of_that_head", t_a_forged_forget_loses_the_result_of_that_head},
    {"a_node_stored_as_away_gets_work_after_a_head_restart", t_a_node_stored_as_away_gets_work_after_a_head_restart},
    {"the_head_folds_its_log_again_to_the_same_state", t_the_head_folds_its_log_again_to_the_same_state},
    {"a_box_lives_on_while_its_node_process_is_down", t_a_box_lives_on_while_its_node_process_is_down},
    {"a_job_needs_a_head_that_runs", t_a_job_needs_a_head_that_runs},
    {"more_changes_of_health_than_the_inbox_holds_are_stored", t_more_changes_of_health_than_the_inbox_holds_are_stored})
