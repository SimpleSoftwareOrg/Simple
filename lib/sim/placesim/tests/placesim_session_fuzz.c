#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/sim/placesim/tests/placesim_kit.h"

enum { FUZZ_JOBS = 10, FUZZ_ACCOUNTS = 2 };

static const uint64_t FUZZ_WINDOW_US = 3600000000u;

typedef struct fuzz_session_item {
    uint16_t later_ms;
    uint16_t run_ms;
    uint16_t rest_kib;
    uint16_t peak_kib;
    uint8_t flags;
    uint8_t peak_count;
    uint16_t peak_start_ms;
    uint16_t peak_duration_ms;
    uint16_t peak_period_ms;
} fuzz_session_item;

typedef struct fuzz_session_input {
    uint32_t left_ppm[FUZZ_ACCOUNTS];
    uint32_t hour_ppm[FUZZ_ACCOUNTS];
    fuzz_session_item items[FUZZ_JOBS];
} fuzz_session_input;

static fuzz_session_input g_fuzz_input;
static placesim g_sim;
static placesim_account g_accounts[FUZZ_ACCOUNTS];
static placesim_session_job g_meta[FUZZ_JOBS];
static placesim_sessions g_sessions;
static placesim_result g_first;
static placesim_result g_second;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void setup_accounts(void) {
    for (uint32_t index = 0; index < FUZZ_ACCOUNTS; index++) {
        uint32_t left = g_fuzz_input.left_ppm[index] % (ACCOUNTROOM_WHOLE_PPM + 1u);
        uint32_t hour = g_fuzz_input.hour_ppm[index] % (ACCOUNTROOM_HOUR_MOST_PPM + 1u);
        g_accounts[index] = (placesim_account){
            .room = {.window_count = 1,
                     .window = {{.sampled_us = 0,
                                 .reset_us = (int64_t)FUZZ_WINDOW_US,
                                 .length_us = FUZZ_WINDOW_US,
                                 .left_ppm = left,
                                 .fresh_ppm = ACCOUNTROOM_WHOLE_PPM,
                                 .hour_ppm = {hour},
                                 .hour_known = {true},
                                 .left_known = true}}},
            .fresh_us = FUZZ_WINDOW_US};
    }
}

static void setup_jobs(void) {
    uint64_t asked_ms = 0;
    for (uint32_t index = 0; index < FUZZ_JOBS; index++) {
        const fuzz_session_item *item = &g_fuzz_input.items[index];
        placesim_job *job;
        placesim_session_job *meta = &g_meta[index];
        asked_ms += item->later_ms;
        job = placesim_kit_job(asked_ms, (uint32_t)(item->run_ms % 5000u) + 1u, 0);
        job->truth.memory_kib = (uint32_t)(item->rest_kib % 2000u) + 1u;
        job->truth.space_kib = 10;
        meta->is_session = (item->flags & 1u) != 0;
        meta->parent_job = PLACESIM_SESSION_NO_PARENT;
        meta->account = (item->flags & 2u) != 0 ? (item->flags >> 2u) % FUZZ_ACCOUNTS : PLACESIM_SESSION_NO_ACCOUNT;
        if (!meta->is_session && index > 0 && g_meta[index - 1u].is_session && (item->flags & 8u) != 0) {
            meta->parent_job = index - 1u;
            meta->account = PLACESIM_SESSION_NO_ACCOUNT;
        }
        meta->safe_peak_kib = job->truth.memory_kib + (item->peak_kib % 2000u);
        meta->peak_kib = meta->safe_peak_kib;
        meta->peak_count = item->peak_count % (PLACESIM_SESSION_PEAKS + 1u);
        meta->peak_start_ms = item->peak_start_ms % 2000u;
        meta->peak_duration_ms = item->peak_duration_ms % 500u;
        meta->peak_period_ms = item->peak_period_ms % 500u;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&g_fuzz_input, 0, sizeof g_fuzz_input);
    memset(g_meta, 0, sizeof g_meta);
    if (size != 0) memcpy(&g_fuzz_input, data, size < sizeof g_fuzz_input ? size : sizeof g_fuzz_input);
    (void)placesim_kit_begin();
    placesim_kit_machine(4000, 1000)->size.memory_kib = 4500;
    setup_accounts();
    setup_jobs();
    g_sessions = (placesim_sessions){.accounts = g_accounts, .account_count = FUZZ_ACCOUNTS, .jobs = g_meta};
    placesim_kit_plan()->sessions = &g_sessions;
    if (placesim_run(&g_sim, placesim_kit_plan(), &g_first) != PLACESIM_OK) return 0;
    require(g_first.ended + g_first.never_fits + g_first.left_waiting + g_sim.session_loads.session_stuck == FUZZ_JOBS);
    require(placesim_run(&g_sim, placesim_kit_plan(), &g_second) == PLACESIM_OK);
    require(memcmp(&g_first, &g_second, sizeof g_first) == 0);
    return 0;
}
