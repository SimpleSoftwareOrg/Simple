#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/placesim/tests/placesim_kit.h"

enum { TEST_JOBS = 16, TEST_HOUR_MS = 3600000 };

static const uint64_t TEST_HOUR_US = 3600000000u;

static placesim g_sim;
static placesim_result g_result;
static placesim_account g_accounts[PLACESIM_SESSION_ACCOUNTS + 1];
static placesim_session_job g_meta[TEST_JOBS];
static placesim_sessions g_sessions;

static placesim_plan *session_begin(uint32_t account_count) {
    placesim_plan *plan = placesim_kit_begin();
    memset(g_accounts, 0, sizeof g_accounts);
    memset(g_meta, 0, sizeof g_meta);
    for (uint32_t index = 0; index < TEST_JOBS; index++) {
        g_meta[index].parent_job = PLACESIM_SESSION_NO_PARENT;
        g_meta[index].account = PLACESIM_SESSION_NO_ACCOUNT;
    }
    g_sessions = (placesim_sessions){.accounts = g_accounts, .account_count = account_count, .jobs = g_meta};
    plan->sessions = &g_sessions;
    return plan;
}

static void init_account(uint32_t index, uint32_t left_ppm, uint32_t fresh_ppm, uint64_t hour_ppm) {
    g_accounts[index] = (placesim_account){
        .room = {.window_count = 1,
                 .window = {{.sampled_us = 0,
                             .reset_us = (int64_t)TEST_HOUR_US,
                             .length_us = TEST_HOUR_US,
                             .left_ppm = left_ppm,
                             .fresh_ppm = fresh_ppm,
                             .hour_ppm = {hour_ppm},
                             .hour_known = {true},
                             .left_known = true}}},
        .fresh_us = TEST_HOUR_US};
}

typedef struct session_spec {
    uint32_t index;
    uint64_t asked_ms;
    uint32_t run_ms;
    uint32_t rest_kib;
    uint32_t peak_kib;
    uint32_t account;
} session_spec;

static void add_session_spec(session_spec spec) {
    placesim_job *job = placesim_kit_job(spec.asked_ms, spec.run_ms, 0);
    job->truth.memory_kib = spec.rest_kib;
    job->truth.space_kib = 10;
    g_meta[spec.index].is_session = true;
    g_meta[spec.index].account = spec.account;
    g_meta[spec.index].safe_peak_kib = spec.peak_kib;
    g_meta[spec.index].peak_kib = spec.peak_kib;
}

static void add_session(uint32_t index, uint32_t run_ms, uint32_t rest_kib, uint32_t peak_kib) {
    add_session_spec((session_spec){index, 0, run_ms, rest_kib, peak_kib, PLACESIM_SESSION_NO_ACCOUNT});
}

static placesim_job *add_build(uint32_t index, uint32_t parent, uint64_t asked_ms, uint32_t run_ms) {
    placesim_job *job = placesim_kit_job(asked_ms, run_ms, 0);
    job->truth.memory_kib = 1000;
    job->truth.space_kib = 10;
    g_meta[index].parent_job = parent;
    return job;
}

static void sessions_at_rest_do_not_take_their_peak(ctest_t *test) {
    session_begin(0);
    placesim_kit_machine(4000, 1000)->size.memory_kib = 10000;
    for (uint32_t index = 0; index < 4; index++) add_session(index, 1000, 1000, 4000);
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 4);
    CHECK_EQ_U64(test, g_result.longest_wait_ms, 0);
    CHECK_EQ_U64(test, g_result.mean_ms, 1000);
    CHECK_EQ_U64(test, g_sim.session_loads.first_full, PLACESIM_DIM_NONE);
}

static void fifth_session_waits_for_memory_with_two_bursts(ctest_t *test) {
    session_begin(0);
    placesim_kit_machine(4000, 1000)->size.memory_kib = 10000;
    for (uint32_t index = 0; index < 5; index++) add_session(index, 1000, 1000, 4000);
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 5);
    CHECK_EQ_U64(test, g_result.longest_wait_ms, 1000);
    CHECK_EQ_U64(test, g_sim.session_loads.first_full, PLACESIM_DIM_MEMORY);
}

static void a_session_waits_for_its_own_build_and_holds_its_memory(ctest_t *test) {
    session_begin(0);
    placesim_kit_machine(2000, 1000)->size.memory_kib = 3000;
    add_session(0, 1000, 1000, 1000);
    add_build(1, 0, 200, 600)->truth.memory_kib = 1500;
    placesim_kit_job(250, 500, 0)->truth.memory_kib = 2500;
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 3);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[1], 800);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 1600);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[2], 2100);
}

static void session_waits_for_build_on_other_machine(ctest_t *test) {
    session_begin(0);
    placesim_kit_machine(2000, 1000)->size.memory_kib = 2000;
    placesim_kit_machine(2000, 1000)->size.memory_kib = 2000;
    add_session(0, 1000, 1500, 1500);
    add_build(1, 0, 200, 500);
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 2);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[1], 700);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 1500);
}

static void session_waits_for_late_build_after_rest_finishes(ctest_t *test) {
    session_begin(0);
    placesim_kit_machine(2000, 1000)->size.memory_kib = 3000;
    add_session(0, 100, 1000, 1000);
    add_build(1, 0, 200, 500);
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 2);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[1], 700);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 700);
}

static void the_account_can_be_the_first_thing_that_is_full(ctest_t *test) {
    session_begin(1);
    init_account(0, ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM, 600000);
    placesim_kit_machine(8000, 1000)->size.memory_kib = 64000;
    add_session_spec((session_spec){0, 0, TEST_HOUR_MS, 1000, 2000, 0});
    add_session_spec((session_spec){1, 0, TEST_HOUR_MS, 1000, 2000, 0});
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 2);
    CHECK_EQ_U64(test, g_result.longest_wait_ms, 1200000);
    CHECK_EQ_U64(test, g_sim.session_loads.first_full, PLACESIM_DIM_ACCOUNT);
    CHECK_EQ_U64(test, g_sim.session_loads.first_full_ms, 0);
    CHECK(test, g_sim.session_loads.wait_counts[PLACESIM_DIM_ACCOUNT] > 0);
}

static void one_place_one_account_build_does_not_block(ctest_t *test) {
    session_begin(1);
    init_account(0, ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM);
    placesim_kit_machine(2000, 1000)->size.memory_kib = 2500;
    add_session_spec((session_spec){0, 0, TEST_HOUR_MS, 1000, 1500, 0});
    add_session_spec((session_spec){1, 500, TEST_HOUR_MS, 1000, 1500, 0});
    add_build(2, 0, 1000, 1000);
    g_meta[2].account = 0;
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 3);
    CHECK_EQ_U64(test, g_result.left_waiting, 0);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[2], 2000);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], TEST_HOUR_MS + 1000u);
    CHECK_EQ_U64(test, g_sim.session_loads.first_full, PLACESIM_DIM_ACCOUNT);
}

static void unknown_account_blocks_session(ctest_t *test) {
    session_begin(1);
    init_account(0, ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM, 100000);
    g_accounts[0].room.window[0].left_known = false;
    placesim_kit_machine(2000, 1000)->size.memory_kib = 4000;
    add_session_spec((session_spec){0, 0, 1000, 500, 1000, 0});
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 0);
    CHECK_EQ_U64(test, g_result.left_waiting, 1);
    CHECK_EQ_U64(test, g_sim.session_loads.first_full, PLACESIM_DIM_ACCOUNT);
}

static void add_mixed_jobs(void) {
    placesim_kit_machine(2000, 1000)->held_s = 1;
    (void)placesim_kit_machine(2000, 500);
    for (uint32_t index = 0; index < 12; index++) {
        placesim_job *job = placesim_kit_job((uint64_t)index * 200u, 1000u + 700u * (index % 5u), 900u * (index % 4u));
        job->truth.memory_kib = index == 11 ? 5000u : 60u + 45u * (index % 6u);
        job->truth.disk_kib = 300;
    }
}

static void a_plan_without_sessions_gives_the_same_bytes(ctest_t *test) {
    static const placesim_pace paces[2] = {{.disk_kib_per_s = 200, .link_kib_per_s = 100, .keep_s = 1}, {.link_kib_per_s = 50}};
    static const placesim_input inputs[12] = {{1, 5}, {2, 5}, {1, 5}, {0, 5}, {2, 5}, {1, 5}};
    static const uint32_t set_kib[2] = {40, 90};
    static const placesim_moving moving = {.paces = paces, .inputs = inputs, .set_kib = set_kib, .set_count = 2};
    static const placesim_result as_before = {9298, 12899, 14900, 12899, 7346, 11, 17, 1, 0, 586, 0, 0};
    static const placesim_loads loads_before = {30827, {133120, 122880}, {38400, 10240}};
    static const placesim_session_loads no_loads;
    placesim_plan *plan = placesim_kit_begin();
    plan->moving = &moving;
    plan->prognosis.expect = placesim_kit_expect_100;
    add_mixed_jobs();
    CHECK_EQ_U64(test, placesim_run(&g_sim, plan, &g_result), PLACESIM_OK);
    CHECK_EQ_MEM(test, &g_result, sizeof g_result, &as_before, sizeof as_before);
    CHECK_EQ_MEM(test, &g_sim.loads, sizeof g_sim.loads, &loads_before, sizeof loads_before);
    CHECK_EQ_MEM(test, &g_sim.session_loads, sizeof no_loads, &no_loads, sizeof no_loads);
}

static void peaks_fire_and_detect_overlap(ctest_t *test) {
    session_begin(0);
    placesim_kit_machine(4000, 1000)->size.memory_kib = 10000;
    add_session(0, 1000, 1000, 4000);
    add_session(1, 1000, 1000, 4000);
    add_session(2, 1000, 1000, 4000);
    for (uint32_t index = 0; index < 3; index++) {
        g_meta[index].peak_count = 1;
        g_meta[index].peak_start_ms = 200;
        g_meta[index].peak_duration_ms = 100;
        g_meta[index].peak_period_ms = 500;
    }
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_sim.session_loads.peaks_fired, 3);
    CHECK_EQ_U64(test, g_sim.session_loads.peak_above_size, 1);
}

static void peak_exceeding_safe_peak_stops_session(ctest_t *test) {
    session_begin(0);
    placesim_kit_machine(2000, 1000)->size.memory_kib = 10000;
    add_session(0, 1000, 1000, 2000);
    g_meta[0].peak_count = 1;
    g_meta[0].peak_start_ms = 100;
    g_meta[0].peak_duration_ms = 50;
    g_meta[0].peak_kib = 3000;
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.stopped, 1);
    CHECK_EQ_U64(test, g_result.ended, 1);
}

static void unknown_safe_peak_never_fits(ctest_t *test) {
    session_begin(0);
    placesim_kit_machine(2000, 1000)->size.memory_kib = 10000;
    add_session(0, 1000, 1000, DEMAND_UNKNOWN);
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.never_fits, 1);
    CHECK_EQ_U64(test, g_result.ended, 0);
}

static void session_limits_at_and_above(ctest_t *test) {
    session_begin(PLACESIM_SESSION_ACCOUNTS);
    for (uint32_t index = 0; index <= PLACESIM_SESSION_ACCOUNTS; index++) init_account(index, 1000000, 1000000, 100000);
    placesim_kit_machine(2000, 1000)->size.memory_kib = 10000;
    add_session_spec((session_spec){0, 0, 1000, 1000, 2000, 0});
    g_meta[0].peak_count = PLACESIM_SESSION_PEAKS;
    g_meta[0].peak_period_ms = 10;
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    g_sessions.account_count = PLACESIM_SESSION_ACCOUNTS + 1u;
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_E_JOB);
    g_sessions.account_count = 1;
    g_meta[0].peak_count = PLACESIM_SESSION_PEAKS + 1u;
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_E_JOB);
    g_meta[0].peak_count = 0;
    g_meta[0].account = 1;
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_E_JOB);
    g_meta[0].account = 0;
    g_meta[0].kind = ACCOUNTROOM_KINDS;
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_E_JOB);
    g_meta[0].kind = 0;
    add_build(1, 0, 0, 100);
    g_meta[1].parent_job = 1;
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_E_JOB);
    g_meta[1].parent_job = 0;
    g_meta[1].is_session = true;
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_E_JOB);
}

static void build_never_fits_on_first_entry(ctest_t *test) {
    session_begin(0);
    placesim_kit_machine(2000, 1000)->size.memory_kib = 10000;
    add_session(0, 1000, 1000, 1000);
    add_build(1, 0, 200, 500)->truth.memory_kib = 50000;
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 1);
    CHECK_EQ_U64(test, g_result.never_fits, 1);
    CHECK_EQ_U64(test, g_result.left_waiting, 0);
    CHECK_EQ_U64(test, g_sim.jobs[0].builds_done, 1);
    CHECK_EQ_U64(test, g_sim.jobs[0].builds_total, 1);
    CHECK_EQ_U64(test, g_sim.session_loads.session_ended, 1);
}

static void build_never_fits_after_parent_rest_finishes(ctest_t *test) {
    session_begin(0);
    placesim_kit_machine(2000, 1000)->size.memory_kib = 10000;
    add_session(0, 100, 1000, 1000);
    add_build(1, 0, 200, 500)->truth.memory_kib = 50000;
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 1);
    CHECK_EQ_U64(test, g_result.never_fits, 1);
    CHECK_EQ_U64(test, g_result.left_waiting, 0);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 200);
}

static void account_reset_wakes_waiting_sessions(ctest_t *test) {
    session_begin(1);
    init_account(0, 100000, ACCOUNTROOM_WHOLE_PPM, 300000);
    placesim_kit_machine(4000, 1000)->size.memory_kib = 10000;
    add_session_spec((session_spec){0, 0, TEST_HOUR_MS, 1000, 1000, 0});
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 1);
    CHECK_EQ_U64(test, g_result.left_waiting, 0);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 6000000);
    session_begin(1);
    init_account(0, ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM);
    placesim_kit_machine(4000, 1000)->size.memory_kib = 10000;
    add_session_spec((session_spec){0, 0, 2000000, 1000, 1000, 0});
    add_session_spec((session_spec){1, 0, 2000000, 1000, 1000, 0});
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 2);
    CHECK_EQ_U64(test, g_result.left_waiting, 0);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 2000000);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[1], 4000002);
}

static void session_crossing_reset_reserves_and_charges_new_window(ctest_t *test) {
    session_begin(1);
    init_account(0, ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM);
    placesim_kit_machine(4000, 1000)->size.memory_kib = 10000;
    add_session_spec((session_spec){0, 1800000, 3600000, 1000, 1000, 0});
    add_session_spec((session_spec){1, 3600000, 1800000, 1000, 1000, 0});
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 2);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 5400000);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[1], 5400000);
    CHECK_EQ_U64(test, g_sim.accounts[0].view.window[0].left_ppm, 0);
    CHECK_EQ_U64(test, g_sim.accounts[0].reserved_ppm[0], 0);
    session_begin(1);
    init_account(0, ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM);
    placesim_kit_machine(4000, 1000)->size.memory_kib = 10000;
    add_session_spec((session_spec){0, 1800000, 3600000, 1000, 1000, 0});
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 1);
    CHECK_EQ_U64(test, g_sim.accounts[0].view.window[0].left_ppm, 500000);
    CHECK_EQ_U64(test, g_sim.accounts[0].reserved_ppm[0], 0);
    session_begin(1);
    init_account(0, ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM);
    placesim_kit_machine(4000, 1000)->size.memory_kib = 10000;
    add_session_spec((session_spec){0, 1800000, 3600000, 1000, 1000, 0});
    add_session_spec((session_spec){1, 3600000, 2400000, 1000, 1000, 0});
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 2);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 5400000);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[1], 5400000u + 2400000u);
}

static void negative_reset_us_has_no_overflow(ctest_t *test) {
    session_begin(1);
    init_account(0, ACCOUNTROOM_WHOLE_PPM, ACCOUNTROOM_WHOLE_PPM, 100000);
    g_accounts[0].room.window[0].reset_us = -10;
    g_accounts[0].room.window[0].sampled_us = -100;
    placesim_kit_machine(4000, 1000)->size.memory_kib = 10000;
    add_session_spec((session_spec){0, 0, 1000, 1000, 1000, 0});
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 1);
    CHECK_EQ_U64(test, g_result.left_waiting, 0);
}

static void moving_pause_preserves_transfer_and_build_wait(ctest_t *test) {
    static placesim_pace pace = {.link_kib_per_s = 100, .keep_s = 60};
    static placesim_input inputs_bring[2] = {{.set = 1}, {.set = 0}};
    static uint32_t sets_bring[1] = {100};
    static placesim_moving moving_bring = {.paces = &pace, .inputs = inputs_bring, .set_kib = sets_bring, .set_count = 1};
    static placesim_input inputs_wait[3] = {{.set = 1}, {.set = 0}, {.set = 2}};
    static uint32_t sets_wait[2] = {20, 15};
    static placesim_moving moving_wait = {.paces = &pace, .inputs = inputs_wait, .set_kib = sets_wait, .set_count = 2};
    placesim_plan *plan = session_begin(0);
    placesim_kit_machine(2000, 1000)->size.memory_kib = 10000;
    plan->moving = &moving_bring;
    add_session(0, 100, 1000, 1000);
    add_build(1, 0, 200, 100);
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 2);
    CHECK_EQ_U64(test, g_sim.kept[0][0].here, 1);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 1200);
    plan = session_begin(0);
    placesim_kit_machine(4000, 1000)->size.memory_kib = 20000;
    plan->moving = &moving_wait;
    add_session(0, 1000, 1000, 1000);
    add_build(1, 0, 400, 600);
    placesim_kit_job(400, 100, 0)->truth.memory_kib = 1000;
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 3);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[2], 650);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[1], 1000);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 1800);
}

static demand expect_1000(void *context, const placesim_question *question) {
    demand expected = placesim_kit_plan()->jobs[question->job].truth;
    (void)context;
    expected.safe_memory_kib = 1000;
    expected.safe_space_kib = 10;
    return expected;
}

static void rest_stop_with_zero_peaks_ignores_peak_kib(ctest_t *test) {
    session_begin(0);
    placesim_kit_machine(2000, 1000)->size.memory_kib = 4000;
    add_session(0, 1000, 2000, 4000);
    g_meta[0].peak_kib = 50000;
    g_meta[0].peak_count = 0;
    placesim_kit_plan()->prognosis.expect = expect_1000;
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 1);
    CHECK_EQ_U64(test, g_result.stopped, 1);
    CHECK_EQ_U64(test, g_result.never_fits, 0);
}

static void urgent_build_runs_before_waiting_session(ctest_t *test) {
    placesim_job *build;
    session_begin(0);
    placesim_kit_machine(2000, 1000)->size.memory_kib = 3000;
    add_session(0, 1000, 1000, 1000);
    placesim_kit_job(0, 400, 0)->truth.memory_kib = 1500;
    add_session_spec((session_spec){2, 100, 500, 1500, 1500, PLACESIM_SESSION_NO_ACCOUNT});
    build = add_build(3, 0, 200, 300);
    build->truth.memory_kib = 1500;
    build->truth.processor_ms = 300;
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &g_result), PLACESIM_OK);
    CHECK_EQ_U64(test, g_result.ended, 4);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[3], 700);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[2], 1200);
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[0], 1500);
}

CTEST_SUITE("placesim_session",
            {"sessions_at_rest_do_not_take_their_peak", sessions_at_rest_do_not_take_their_peak},
            {"fifth_session_waits_for_memory_with_two_bursts", fifth_session_waits_for_memory_with_two_bursts},
            {"a_session_waits_for_its_own_build_and_holds_its_memory", a_session_waits_for_its_own_build_and_holds_its_memory},
            {"session_waits_for_build_on_other_machine", session_waits_for_build_on_other_machine},
            {"session_waits_for_late_build_after_rest_finishes", session_waits_for_late_build_after_rest_finishes},
            {"the_account_can_be_the_first_thing_that_is_full", the_account_can_be_the_first_thing_that_is_full},
            {"one_place_one_account_build_does_not_block", one_place_one_account_build_does_not_block},
            {"unknown_account_blocks_session", unknown_account_blocks_session},
            {"a_plan_without_sessions_gives_the_same_bytes", a_plan_without_sessions_gives_the_same_bytes},
            {"peaks_fire_and_detect_overlap", peaks_fire_and_detect_overlap},
            {"peak_exceeding_safe_peak_stops_session", peak_exceeding_safe_peak_stops_session},
            {"unknown_safe_peak_never_fits", unknown_safe_peak_never_fits},
            {"session_limits_at_and_above", session_limits_at_and_above},
            {"build_never_fits_on_first_entry", build_never_fits_on_first_entry},
            {"build_never_fits_after_parent_rest_finishes", build_never_fits_after_parent_rest_finishes},
            {"account_reset_wakes_waiting_sessions", account_reset_wakes_waiting_sessions},
            {"session_crossing_reset_reserves_and_charges_new_window", session_crossing_reset_reserves_and_charges_new_window},
            {"negative_reset_us_has_no_overflow", negative_reset_us_has_no_overflow},
            {"moving_pause_preserves_transfer_and_build_wait", moving_pause_preserves_transfer_and_build_wait},
            {"rest_stop_with_zero_peaks_ignores_peak_kib", rest_stop_with_zero_peaks_ignores_peak_kib},
            {"urgent_build_runs_before_waiting_session", urgent_build_runs_before_waiting_session})
