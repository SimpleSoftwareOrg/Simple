#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/placesim/tests/placesim_kit.h"

enum { EDGE_JOBS = 8, EDGE_HOUR_MS = 3600000 };

static const uint64_t EDGE_HOUR_US = 3600000000u;

static placesim g_edge_sim;
static placesim_result g_edge_result;
static placesim_account g_edge_accounts[2];
static placesim_session_job g_edge_meta[EDGE_JOBS];
static placesim_sessions g_edge_sessions;

static placesim_plan *edge_begin(uint32_t account_count) {
    placesim_plan *plan = placesim_kit_begin();
    memset(g_edge_accounts, 0, sizeof g_edge_accounts);
    memset(g_edge_meta, 0, sizeof g_edge_meta);
    for (uint32_t index = 0; index < EDGE_JOBS; index++) {
        g_edge_meta[index].parent_job = PLACESIM_SESSION_NO_PARENT;
        g_edge_meta[index].account = PLACESIM_SESSION_NO_ACCOUNT;
    }
    g_edge_sessions = (placesim_sessions){.accounts = g_edge_accounts, .account_count = account_count, .jobs = g_edge_meta};
    plan->sessions = &g_edge_sessions;
    return plan;
}

static void edge_init_account(void) {
    accountroom_window *window = &g_edge_accounts[0].room.window[0];
    g_edge_accounts[0].room.window_count = 1;
    g_edge_accounts[0].fresh_us = EDGE_HOUR_US;
    window->reset_us = (int64_t)EDGE_HOUR_US;
    window->length_us = EDGE_HOUR_US;
    window->left_ppm = ACCOUNTROOM_WHOLE_PPM;
    window->fresh_ppm = ACCOUNTROOM_WHOLE_PPM;
    window->hour_ppm[0] = ACCOUNTROOM_WHOLE_PPM;
    window->hour_known[0] = true;
    window->left_known = true;
}

static void edge_session(uint32_t index, uint64_t asked_ms, uint32_t run_ms, uint32_t mem_kib) {
    placesim_job *job = placesim_kit_job(asked_ms, run_ms, 0);
    job->truth.memory_kib = mem_kib;
    job->truth.space_kib = 10;
    g_edge_meta[index].is_session = true;
    g_edge_meta[index].safe_peak_kib = mem_kib;
    g_edge_meta[index].peak_kib = mem_kib;
}

static void edge_account_session(uint32_t index, uint64_t asked_ms, uint32_t run_ms, uint32_t mem_kib) {
    edge_session(index, asked_ms, run_ms, mem_kib);
    g_edge_meta[index].account = 0;
}

static void edge_build(uint32_t index, uint32_t parent, uint64_t asked_ms, uint32_t run_ms) {
    placesim_job *job = placesim_kit_job(asked_ms, run_ms, 0);
    job->truth.memory_kib = 1000;
    job->truth.space_kib = 10;
    g_edge_meta[index].parent_job = parent;
}

static void moving_build_takes_over_paused_parent_set(ctest_t *test) {
    static placesim_pace pace = {.link_kib_per_s = 100, .keep_s = 60};
    static placesim_input inputs_same[2] = {{.set = 1}, {.set = 1}};
    static uint32_t sets_same[1] = {100};
    static placesim_moving moving_same = {.paces = &pace, .inputs = inputs_same, .set_kib = sets_same, .set_count = 1};
    placesim_plan *plan = edge_begin(0);
    placesim_kit_machine(4000, 1000)->size.memory_kib = 10000;
    plan->moving = &moving_same;
    edge_session(0, 0, 100, 1000);
    edge_build(1, 0, 200, 100);
    CHECK_EQ_U64(test, placesim_run(&g_edge_sim, placesim_kit_plan(), &g_edge_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_edge_result.ended, 2);
    CHECK_EQ_U64(test, g_edge_result.never_fits, 0);
    CHECK_EQ_U64(test, g_edge_result.left_waiting, 0);
    CHECK_EQ_U64(test, g_edge_sim.kept[0][0].here, 1);
    CHECK_EQ_U64(test, g_edge_sim.loads.moved_bytes[0], 100u * 1024u);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[1], 1100);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 1200);
    plan = edge_begin(0);
    placesim_kit_machine(4000, 1000)->size.memory_kib = 10000;
    plan->moving = &moving_same;
    edge_session(0, 0, 1000, 1000);
    edge_build(1, 0, 200, 500);
    CHECK_EQ_U64(test, placesim_run(&g_edge_sim, placesim_kit_plan(), &g_edge_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_edge_result.ended, 2);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[1], 1500);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 2500);
}

static void moving_pause_hands_off_to_waiting_job(ctest_t *test) {
    static placesim_pace pace = {.link_kib_per_s = 100, .keep_s = 60};
    static placesim_input inputs_handoff[3] = {{.set = 1}, {.set = 1}, {.set = 0}};
    static uint32_t sets_handoff[1] = {100};
    static placesim_moving moving_handoff = {.paces = &pace, .inputs = inputs_handoff, .set_kib = sets_handoff, .set_count = 1};
    placesim_plan *plan = edge_begin(0);
    placesim_kit_machine(4000, 1000)->size.memory_kib = 2000;
    plan->moving = &moving_handoff;
    edge_session(0, 0, 100, 1000);
    placesim_kit_job(100, 100, 0)->truth.memory_kib = 1000;
    edge_build(2, 0, 200, 100);
    CHECK_EQ_U64(test, placesim_run(&g_edge_sim, placesim_kit_plan(), &g_edge_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_edge_result.ended, 3);
    CHECK_EQ_U64(test, g_edge_result.never_fits, 0);
    CHECK_EQ_U64(test, g_edge_result.left_waiting, 0);
    CHECK_EQ_U64(test, g_edge_sim.loads.moved_bytes[0], 100u * 1024u);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[1], 1100);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[2], 1200);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 1300);
}

static void check_ended_at(ctest_t *test, uint32_t job, uint64_t expected_ms) {
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[job], expected_ms);
}

static void paused_session_keeps_account_room(ctest_t *test) {
    edge_begin(1);
    edge_init_account();
    placesim_kit_machine(4000, 1000)->size.memory_kib = 10000;
    edge_account_session(0, 0, 3000000, 1000);
    edge_build(1, 0, 0, EDGE_HOUR_MS);
    g_edge_meta[1].account = 0;
    edge_account_session(2, 0, 3000000, 1000);
    CHECK_EQ_U64(test, placesim_run(&g_edge_sim, placesim_kit_plan(), &g_edge_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_edge_result.ended, 3);
    check_ended_at(test, 0, EDGE_HOUR_MS + 3000000u);
    check_ended_at(test, 2, 9600003);
}

static void slowed_session_keeps_account_room(ctest_t *test) {
    edge_begin(1);
    edge_init_account();
    placesim_kit_machine(4000, 500)->size.memory_kib = 10000;
    edge_account_session(0, 0, 3000000, 1000);
    edge_account_session(1, EDGE_HOUR_MS, 1200000, 1000);
    CHECK_EQ_U64(test, placesim_run(&g_edge_sim, placesim_kit_plan(), &g_edge_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_edge_result.ended, 2);
    check_ended_at(test, 0, 6000000);
    check_ended_at(test, 1, 8400002);
}

static void finished_rest_waiting_for_build_keeps_account_room(ctest_t *test) {
    edge_begin(1);
    edge_init_account();
    placesim_kit_machine(4000, 1000)->size.memory_kib = 10000;
    edge_account_session(0, 0, 100000, 1000);
    edge_build(1, 0, 100000, 6500000);
    edge_account_session(2, EDGE_HOUR_MS, 3000000, 1000);
    CHECK_EQ_U64(test, placesim_run(&g_edge_sim, placesim_kit_plan(), &g_edge_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_edge_result.ended, 3);
    check_ended_at(test, 0, 6600000);
    check_ended_at(test, 2, 9600003);
}

static void second_place_pass_does_not_double_count_wait(ctest_t *test) {
    edge_begin(0);
    placesim_kit_machine(4000, 1000)->size.memory_kib = 10000;
    edge_session(0, 0, 1000, 5000);
    edge_session(1, 0, 1000, 6000);
    edge_build(2, 0, 0, 500);
    CHECK_EQ_U64(test, placesim_run(&g_edge_sim, placesim_kit_plan(), &g_edge_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_edge_result.ended, 3);
    CHECK_EQ_U64(test, g_edge_sim.session_loads.wait_counts[PLACESIM_DIM_MEMORY], 2);
}

CTEST_SUITE("placesim_session_edge",
            {"moving_build_takes_over_paused_parent_set", moving_build_takes_over_paused_parent_set},
            {"moving_pause_hands_off_to_waiting_job", moving_pause_hands_off_to_waiting_job},
            {"paused_session_keeps_account_room", paused_session_keeps_account_room},
            {"slowed_session_keeps_account_room", slowed_session_keeps_account_room},
            {"finished_rest_waiting_for_build_keeps_account_room", finished_rest_waiting_for_build_keeps_account_room},
            {"second_place_pass_does_not_double_count_wait", second_place_pass_does_not_double_count_wait})
