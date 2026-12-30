#include "lib/sim/placesim/tests/placesim_session_kit.h"

#include <string.h>

static const uint64_t SESSION_KIT_HOUR_US = 3600000000u;

static placesim g_session_sim;
static placesim_account g_session_account;
static placesim_session_job g_session_jobs[SESSION_KIT_JOBS];
static placesim_sessions g_sessions;

placesim_plan *placesim_session_kit_begin(uint32_t memory_kib) {
    placesim_plan *plan = placesim_kit_begin();
    memset(&g_session_account, 0, sizeof g_session_account);
    memset(g_session_jobs, 0, sizeof g_session_jobs);
    for (uint32_t index = 0; index < SESSION_KIT_JOBS; index++) {
        g_session_jobs[index].parent_job = PLACESIM_SESSION_NO_PARENT;
        g_session_jobs[index].account = PLACESIM_SESSION_NO_ACCOUNT;
    }
    g_sessions = (placesim_sessions){.accounts = &g_session_account, .jobs = g_session_jobs};
    plan->sessions = &g_sessions;
    placesim_kit_machine(64000, 1000)->size.memory_kib = memory_kib;
    return plan;
}

accountroom_window *placesim_session_kit_account(uint32_t left_ppm, uint64_t hour_ppm) {
    accountroom_window *window = &g_session_account.room.window[g_session_account.room.window_count];
    g_sessions.account_count = 1;
    g_session_account.room.window_count++;
    g_session_account.fresh_us = SESSION_KIT_HOUR_US;
    *window = (accountroom_window){.reset_us = (int64_t)SESSION_KIT_HOUR_US,
                                   .length_us = SESSION_KIT_HOUR_US,
                                   .left_ppm = left_ppm,
                                   .fresh_ppm = ACCOUNTROOM_WHOLE_PPM,
                                   .hour_ppm = {hour_ppm},
                                   .hour_known = {true},
                                   .left_known = true};
    return window;
}

placesim_session_job *placesim_session_kit_job(session_kit_spec spec) {
    placesim_job *job = placesim_kit_job(spec.asked_ms, spec.run_ms, 0);
    placesim_session_job *meta = &g_session_jobs[spec.index];
    job->truth.memory_kib = spec.memory_kib;
    job->truth.space_kib = 0;
    meta->account = spec.account;
    meta->safe_peak_kib = spec.memory_kib;
    meta->peak_kib = spec.memory_kib;
    return meta;
}

void placesim_session_kit_session(session_kit_spec spec) {
    placesim_session_kit_job(spec)->is_session = true;
}

void placesim_session_kit_build(uint32_t parent, session_kit_spec spec) {
    placesim_session_kit_job(spec)->parent_job = parent;
}

const placesim *placesim_session_kit_run(ctest_t *test) {
    placesim_result result;
    CHECK_EQ_U64(test, placesim_run(&g_session_sim, placesim_kit_plan(), &result), PLACESIM_OK);
    CHECK_EQ_U64(test, result.ended + result.never_fits + result.left_waiting + g_session_sim.session_loads.session_stuck,
                 placesim_kit_plan()->job_count);
    return &g_session_sim;
}

void placesim_session_kit_ended(ctest_t *test, uint32_t job, uint64_t expected_ms) {
    CHECK_EQ_U64(test, placesim_kit_heard()->ended_ms[job], expected_ms);
}
