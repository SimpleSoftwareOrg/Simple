#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/placesim/tests/placesim_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { ROUNDS = 3000, REAL_JOBS = 8, TICKS = 12, RANDOM_ACCOUNTS = 2, RANDOM_JOBS = REAL_JOBS * (TICKS + 1), LARGEST_KIB = 4000 };

typedef struct random_figures {
    uint64_t ended_ms[RANDOM_JOBS];
    uint64_t ended;
    uint64_t left_waiting;
    uint64_t stuck;
} random_figures;

static placesim g_sim;
static simrng_t g_rng;
static placesim_account g_accounts[RANDOM_ACCOUNTS];
static placesim_session_job g_meta[RANDOM_JOBS];
static placesim_sessions g_sessions;
static placesim_job *g_ticks[RANDOM_JOBS];
static uint64_t g_tick_ms[RANDOM_JOBS];
static random_figures g_plain;
static random_figures g_ticked;

static uint32_t draw(uint32_t below) {
    return simrng_below(&g_rng, below) & UINT32_MAX;
}

static void draw_account(placesim_account *account) {
    *account = (placesim_account){.room = {.window_count = 1u + draw(3)}, .fresh_us = 1000000000u};
    for (uint32_t index = 0; index < account->room.window_count; index++) {
        uint64_t length_us = 1000u * (uint64_t)(1u + draw(40000)) + draw(3);
        account->room.window[index] = (accountroom_window){.reset_us = (int64_t)(draw(4) == 0 ? 2u * length_us : length_us),
                                                           .length_us = length_us,
                                                           .left_ppm = draw(ACCOUNTROOM_WHOLE_PPM + 1),
                                                           .fresh_ppm = draw(3) == 0 ? 700000 : ACCOUNTROOM_WHOLE_PPM,
                                                           .hour_ppm = {draw(ACCOUNTROOM_HOUR_MOST_PPM / 5)},
                                                           .hour_known = {true},
                                                           .left_known = true};
    }
}

static uint32_t last_session(uint32_t before) {
    for (uint32_t index = before; index > 0; index--) {
        if (g_meta[index - 1u].is_session) return index - 1u;
    }
    return PLACESIM_SESSION_NO_PARENT;
}

static void draw_real_job(uint64_t asked_ms) {
    uint32_t index = placesim_kit_plan()->job_count;
    uint32_t chosen = draw(4);
    placesim_job *job = placesim_kit_job(asked_ms, 1u + draw(20000), draw(8000));
    placesim_session_job *meta = &g_meta[index];
    job->truth.memory_kib = 1u + draw(1500);
    meta->safe_peak_kib = job->truth.memory_kib + draw(800);
    meta->peak_kib = draw(4) == 0 ? 2u * meta->safe_peak_kib : 0;
    meta->peak_count = draw(2);
    meta->is_session = chosen < 2;
    if (chosen == 2) meta->parent_job = last_session(index);
    if (meta->parent_job == PLACESIM_SESSION_NO_PARENT) meta->account = draw(RANDOM_ACCOUNTS);
}

static void draw_ticks(uint64_t asked_ms) {
    uint64_t tick_ms = asked_ms;
    for (uint32_t index = 0; index < TICKS; index++) {
        uint32_t number = placesim_kit_plan()->job_count;
        tick_ms += draw(3000);
        g_tick_ms[number] = tick_ms;
        g_ticks[number] = placesim_kit_job(asked_ms, 1, 0);
        g_ticks[number]->truth.memory_kib = LARGEST_KIB + 1u;
    }
}

static void draw_plan(void) {
    uint64_t asked_ms = 0;
    uint32_t machines = 1u + draw(2);
    (void)placesim_kit_begin();
    memset(g_meta, 0, sizeof g_meta);
    memset(g_ticks, 0, sizeof g_ticks);
    for (uint32_t index = 0; index < RANDOM_JOBS; index++) {
        g_meta[index].parent_job = PLACESIM_SESSION_NO_PARENT;
        g_meta[index].account = PLACESIM_SESSION_NO_ACCOUNT;
    }
    for (uint32_t index = 0; index < machines; index++) {
        placesim_kit_machine(1000u + draw(8000), 500u + 500u * draw(3))->size.memory_kib = 1000u + draw(LARGEST_KIB - 999);
    }
    for (uint32_t index = 0; index < RANDOM_ACCOUNTS; index++) draw_account(&g_accounts[index]);
    for (uint32_t index = 0; index < REAL_JOBS; index++) {
        draw_real_job(asked_ms);
        draw_ticks(asked_ms);
        asked_ms = g_tick_ms[placesim_kit_plan()->job_count - 1u] + draw(5000);
    }
    g_sessions = (placesim_sessions){g_accounts, RANDOM_ACCOUNTS, g_meta};
    placesim_kit_plan()->sessions = &g_sessions;
}

static void ask_at_the_ticks(void) {
    for (uint32_t index = 0; index < RANDOM_JOBS; index++) {
        if (g_ticks[index] != NULL) g_ticks[index]->asked_ms = g_tick_ms[index];
    }
}

static void run_plan(ctest_t *test, random_figures *figures) {
    placesim_result result;
    memset(figures, 0, sizeof *figures);
    CHECK_EQ_U64(test, placesim_run(&g_sim, placesim_kit_plan(), &result), PLACESIM_OK);
    figures->ended = result.ended;
    figures->left_waiting = result.left_waiting;
    figures->stuck = g_sim.session_loads.session_stuck;
    for (uint32_t index = 0; index < RANDOM_JOBS; index++) {
        if (g_sim.jobs[index].ended) figures->ended_ms[index] = g_sim.plan->jobs[index].asked_ms + g_sim.jobs[index].answer_ms;
    }
}

static void other_moments_change_nothing(ctest_t *test) {
    uint64_t ended = 0;
    uint64_t left_waiting = 0;
    simrng_seed(&g_rng, 1388);
    for (uint32_t round = 0; round < ROUNDS; round++) {
        draw_plan();
        run_plan(test, &g_plain);
        ask_at_the_ticks();
        run_plan(test, &g_ticked);
        CHECK_EQ_MEM(test, &g_plain, sizeof g_plain, &g_ticked, sizeof g_ticked);
        ended += g_plain.ended;
        left_waiting += g_plain.left_waiting;
    }
    CHECK(test, ended > ROUNDS);
    CHECK(test, left_waiting > ROUNDS / 10);
}

CTEST_SUITE("placesim_session_random", {"other_moments_change_nothing", other_moments_change_nothing})
