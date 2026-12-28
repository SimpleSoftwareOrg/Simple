#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_container/tests/container_bench.h"

enum { STALL_S = 600, LAST_RUN = 1000 + RUN_KEEP_ACTIVE_MAX - 1 };

static run_wanted docker_want(uint64_t run_id) {
    run_wanted want = {.run_id = run_id, .task_id = 3u, .wall_limit_ms = CONTAINER_BENCH_WALL_MS,
                       .program_bytes = 6, .cwd_bytes = 9, .stream_mask = 3};
    return want;
}

static run_wanted helper_want(uint64_t run_id) {
    run_wanted want = {.run_id = run_id, .task_id = 3u, .wall_limit_ms = RUN_CONTAINER_KILL_WALL_MS,
                       .arg_count = 1, .program_bytes = 11, .cwd_bytes = 9, .args_bytes = 5, .stream_mask = 3};
    return want;
}

static void t_a_container_want_becomes_a_docker_run(ctest_t *test) {
    run_wanted want = docker_want(1000u);
    clock_wake wake = {.after_s = 1u, .from_s = 0u};
    CHECK(test, container_bench_open());
    CHECK_EQ_I64(test, container_bench_want(1000u, 3u), EVTEST_OK);
    CHECK_EQ_U64(test, container_bench_count(), 3u);
    CHECK(test, container_bench_wanted_is(0u, &want, "dockerruns/1000"));
    CHECK(test, container_bench_start_is(1u, &want, "dockerruns/1000"));
    CHECK(test, container_bench_is(2u, RUN_CLOCK_WAKE, &wake, sizeof wake));
    CHECK_EQ_U64(test, container_bench_slot(1000u)->state, RUN_STATE_REQUESTED);
    CHECK_EQ_U64(test, container_bench_slot(1000u)->task_id, 3u);
}

static void t_a_run_of_another_place_asks_for_its_own_row(ctest_t *test) {
    static const char *const tails[] = {"docker-2runs/1000", "docker-3runs/1000", "docker-4runs/1000"};
    run_wanted want = docker_want(1000u);
    want.program_bytes = 8;
    for (uint8_t place = RUN_PLACE_SECOND; place <= RUN_PLACE_LAST; place++) {
        CHECK(test, container_bench_open() && container_bench_place(1000u, place));
        CHECK_EQ_I64(test, container_bench_want(1000u, 3u), EVTEST_OK);
        CHECK(test, container_bench_wanted_is(0u, &want, tails[place - RUN_PLACE_SECOND]));
    }
}

static void t_a_run_of_the_first_place_asks_for_docker(ctest_t *test) {
    run_wanted want = docker_want(1000u);
    CHECK(test, container_bench_open() && container_bench_place(1000u, RUN_PLACE_FIRST));
    CHECK_EQ_I64(test, container_bench_want(1000u, 3u), EVTEST_OK);
    CHECK(test, container_bench_wanted_is(0u, &want, "dockerruns/1000"));
}

static void t_a_stop_kills_the_run_and_starts_docker_kill(ctest_t *test) {
    proc_kill_wanted kill = {.starts = 1u, .run_id = 1000u, .grace_ms = RUN_CONTAINER_GRACE_MS,
                             .reason = PROC_KILL_CANCEL};
    run_wanted helper = helper_want(run_keep_helper_id(1000u));
    CHECK_EQ_U64(test, helper.run_id, UINT64_C(9223372036854776808));
    CHECK_EQ_U64(test, run_keep_target_of(helper.run_id), 1000u);
    CHECK(test, run_keep_is_helper(helper.run_id) && !run_keep_is_helper(1000u));
    CHECK(test, container_bench_open());
    CHECK_EQ_I64(test, container_bench_want(1000u, 3u), EVTEST_OK);
    CHECK_EQ_I64(test, container_bench_stop(1000u), EVTEST_OK);
    CHECK_EQ_U64(test, container_bench_count(), 3u);
    CHECK(test, container_bench_is(0u, RUN_PROC_KILL_WANTED, &kill, sizeof kill));
    CHECK(test, container_bench_wanted_is(1u, &helper, "docker-killruns/10001000"));
    CHECK(test, container_bench_start_is(2u, &helper, "docker-killruns/10001000"));
    CHECK_EQ_U64(test, container_bench_slot(1000u)->killing, 1u);
    CHECK_EQ_U64(test, container_bench_slot(helper.run_id)->state, RUN_STATE_REQUESTED);
}

static void t_a_stop_that_cannot_apply_sends_nothing(ctest_t *test) {
    run_wanted want = docker_want(1000u);
    run_refused refused = {.run_id = 1000u, .task_id = 3u, .reason = RUN_REFUSED_DUPLICATE};
    CHECK(test, container_bench_open());
    CHECK_EQ_I64(test, container_bench_want(1000u, 3u), EVTEST_OK);
    CHECK_EQ_I64(test, container_bench_stop(1000u), EVTEST_OK);
    CHECK_EQ_I64(test, container_bench_stop(1000u), EVTEST_OK);
    CHECK_EQ_U64(test, container_bench_count(), 0u);
    CHECK_EQ_I64(test, container_bench_stop(2000u), EVTEST_OK);
    CHECK_EQ_U64(test, container_bench_count(), 0u);
    CHECK_EQ_I64(test, container_bench_want(3000u, 3u), EVTEST_OK);
    CHECK_EQ_I64(test, container_bench_answer(RUN_PROC_EXITED, 3000u), EVTEST_OK);
    CHECK_EQ_I64(test, container_bench_stop(3000u), EVTEST_OK);
    CHECK_EQ_U64(test, container_bench_count(), 0u);
    CHECK_EQ_I64(test, container_bench_want(1000u, 3u), EVTEST_OK);
    CHECK_EQ_U64(test, container_bench_count(), 2u);
    CHECK(test, container_bench_wanted_is(0u, &want, "dockerruns/1000"));
    CHECK(test, container_bench_is(1u, RUN_REFUSED, &refused, sizeof refused));
}

static void t_the_stopped_run_reports_killed(ctest_t *test) {
    CHECK(test, container_bench_open());
    CHECK_EQ_I64(test, container_bench_want(1000u, 3u), EVTEST_OK);
    CHECK_EQ_I64(test, container_bench_answer(RUN_PROC_STARTED, 1000u), EVTEST_OK);
    CHECK_EQ_U64(test, container_bench_slot(1000u)->state, RUN_STATE_STARTED);
    CHECK_EQ_I64(test, container_bench_stop(1000u), EVTEST_OK);
    CHECK_EQ_U64(test, container_bench_count(), 3u);
    CHECK_EQ_I64(test, container_bench_answer(RUN_PROC_KILLED, 1000u), EVTEST_OK);
    CHECK_EQ_U64(test, container_bench_slot(1000u)->state, RUN_STATE_KILLED);
    CHECK_EQ_U64(test, run_keep_count(container_bench_table(), RUN_STATE_KILLED), 1u);
}

static bool all_live(void) {
    bool opened = container_bench_open();
    for (uint64_t run_id = 1000u; run_id < 1000u + RUN_KEEP_ACTIVE_MAX; run_id++) {
        opened = opened && container_bench_want(run_id, 3u) == EVTEST_OK;
    }
    return opened && run_keep_active(container_bench_table()) == RUN_KEEP_ACTIVE_MAX;
}

static void t_a_stop_with_every_place_taken_starts_the_helper(ctest_t *test) {
    proc_kill_wanted kill = {.starts = 1u, .run_id = 1000u, .grace_ms = RUN_CONTAINER_GRACE_MS,
                             .reason = PROC_KILL_CANCEL};
    run_refused refused = {.run_id = 1000u + RUN_KEEP_ACTIVE_MAX, .task_id = 3u, .reason = RUN_REFUSED_AT_CAPACITY};
    run_wanted helper = helper_want(run_keep_helper_id(1000u));
    CHECK(test, all_live());
    CHECK_EQ_I64(test, container_bench_stop(1000u), EVTEST_OK);
    CHECK_EQ_U64(test, container_bench_count(), 3u);
    CHECK(test, container_bench_is(0u, RUN_PROC_KILL_WANTED, &kill, sizeof kill));
    CHECK(test, container_bench_wanted_is(1u, &helper, "docker-killruns/10001000"));
    CHECK(test, container_bench_start_is(2u, &helper, "docker-killruns/10001000"));
    CHECK_EQ_U64(test, run_keep_active(container_bench_table()), RUN_KEEP_ACTIVE_MAX + 1u);
    CHECK_EQ_U64(test, run_keep_helpers(container_bench_table()), 1u);
    CHECK_EQ_I64(test, container_bench_want(refused.run_id, 3u), EVTEST_OK);
    CHECK_EQ_U64(test, container_bench_count(), 2u);
    CHECK(test, container_bench_is(1u, RUN_REFUSED, &refused, sizeof refused));
    CHECK_EQ_I64(test, container_bench_stop(1001u), EVTEST_OK);
    CHECK_EQ_U64(test, container_bench_count(), 3u);
    CHECK_EQ_U64(test, run_keep_active(container_bench_table()), RUN_KEEP_ACTIVE_MAX + 2u);
    CHECK_EQ_U64(test, run_keep_helpers(container_bench_table()), 2u);
}

static void t_a_helper_id_without_a_killed_target_is_refused(ctest_t *test) {
    uint64_t helper = run_keep_helper_id(1001u);
    run_refused refused = {.run_id = helper, .task_id = 3u, .reason = RUN_REFUSED_AT_CAPACITY};
    CHECK(test, all_live());
    CHECK_EQ_I64(test, container_bench_want(helper, 3u), EVTEST_OK);
    CHECK_EQ_U64(test, container_bench_count(), 2u);
    CHECK(test, container_bench_is(1u, RUN_REFUSED, &refused, sizeof refused));
    CHECK_EQ_I64(test, container_bench_want(run_keep_helper_id(2000u), 3u), EVTEST_OK);
    CHECK_EQ_U64(test, container_bench_count(), 2u);
    CHECK_EQ_U64(test, run_keep_helpers(container_bench_table()), 0u);
}

static bool all_due_and_four_killed(void) {
    if (!all_live() || container_bench_tick(0u, 100u) != EVTEST_OK) return false;
    return container_bench_tick(STALL_S, 700u) == EVTEST_OK;
}

static void t_a_stop_does_not_wait_behind_the_due_kills(ctest_t *test) {
    proc_kill_wanted kill = {.starts = 1u, .run_id = LAST_RUN, .grace_ms = RUN_CONTAINER_GRACE_MS,
                             .reason = PROC_KILL_CANCEL};
    CHECK(test, all_due_and_four_killed());
    CHECK_EQ_U64(test, container_bench_slot(LAST_RUN)->killing, 0u);
    CHECK_EQ_I64(test, container_bench_stop(LAST_RUN), EVTEST_OK);
    CHECK(test, container_bench_is(0u, RUN_PROC_KILL_WANTED, &kill, sizeof kill));
    CHECK_EQ_U64(test, container_bench_slot(LAST_RUN)->killing, 1u);
    CHECK_EQ_U64(test, container_bench_slot(LAST_RUN)->left_s, RUN_KEEP_MARGIN_S);
}

CTEST_SUITE("run_container",
            {"a_run_of_another_place_asks_for_its_own_row", t_a_run_of_another_place_asks_for_its_own_row},
            {"a_run_of_the_first_place_asks_for_docker", t_a_run_of_the_first_place_asks_for_docker},
            {"a_stop_does_not_wait_behind_the_due_kills", t_a_stop_does_not_wait_behind_the_due_kills},
            {"a_container_want_becomes_a_docker_run", t_a_container_want_becomes_a_docker_run},
            {"a_stop_kills_the_run_and_starts_docker_kill", t_a_stop_kills_the_run_and_starts_docker_kill},
            {"a_stop_that_cannot_apply_sends_nothing", t_a_stop_that_cannot_apply_sends_nothing},
            {"the_stopped_run_reports_killed", t_the_stopped_run_reports_killed},
            {"a_stop_with_every_place_taken_starts_the_helper", t_a_stop_with_every_place_taken_starts_the_helper},
            {"a_helper_id_without_a_killed_target_is_refused", t_a_helper_id_without_a_killed_target_is_refused})
