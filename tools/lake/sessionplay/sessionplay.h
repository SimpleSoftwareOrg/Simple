#ifndef TOOLS_LAKE_SESSIONPLAY_SESSIONPLAY_H
#define TOOLS_LAKE_SESSIONPLAY_SESSIONPLAY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/accountroom/accountroom.h"
#include "lib/sim/placesim/placesim.h"

enum {
    SESSIONPLAY_MACHINES = PLACESIM_MACHINES,
    SESSIONPLAY_ACCOUNTS = PLACESIM_SESSION_ACCOUNTS,
    SESSIONPLAY_NAME_BYTES = 32,
    SESSIONPLAY_LEVELS = 6,
    SESSIONPLAY_SESSIONS = 50,
    SESSIONPLAY_MAX_SEEDS = 1000,
    SESSIONPLAY_MAX_PEAKS = PLACESIM_SESSION_PEAKS,
    SESSIONPLAY_MAX_BUILDS = 16,
    SESSIONPLAY_JOBS = SESSIONPLAY_SESSIONS * (1 + SESSIONPLAY_MAX_BUILDS),
    SESSIONPLAY_LEVEL_JOBS = 65536,
    SESSIONPLAY_WINDOW_MAX_S = 8640000,
    SESSIONPLAY_RUN_MAX_MS = 86400000,
    SESSIONPLAY_DAY_MS = 86400000,
    SESSIONPLAY_SLOWER_MAX_PERCENT = 20,
    SESSIONPLAY_LINE_BYTES = 512
};

typedef struct sessionplay_machine {
    core_str_t name;
    placesim_machine machine;
} sessionplay_machine;

typedef struct sessionplay_machines {
    uint32_t count;
    sessionplay_machine rows[SESSIONPLAY_MACHINES];
} sessionplay_machines;

typedef struct sessionplay_profile {
    core_str_t name;
    uint32_t window_s;
    uint32_t left_ppm;
    uint32_t fresh_ppm;
    uint32_t hour_ppm;
    uint32_t kind;
    uint32_t rest_ms;
    uint32_t rest_cpu_milli;
    uint32_t rest_memory_kib;
    uint32_t rest_space_kib;
    uint32_t safe_peak_kib;
    uint32_t peak_kib;
    uint32_t peak_count;
    uint32_t peak_ms;
    uint32_t build_count;
    uint32_t build_ms;
    uint32_t build_cpu_milli;
    uint32_t build_memory_kib;
    uint32_t build_space_kib;
} sessionplay_profile;

typedef struct sessionplay_profiles {
    uint32_t count;
    sessionplay_profile rows[SESSIONPLAY_ACCOUNTS];
} sessionplay_profiles;

typedef struct sessionplay_out {
    void *context;
    bool (*write)(void *context, const char *text, size_t length);
} sessionplay_out;

typedef struct sessionplay_row {
    uint32_t sessions;
    uint64_t per_hour;
    uint64_t slower_percent;
    uint64_t uncompared;
    uint64_t alone_ms;
    uint64_t stopped;
    uint64_t not_ended;
    uint32_t waves;
    placesim_dimension first_full;
} sessionplay_row;

typedef struct sessionplay_summary {
    uint32_t machine_count;
    uint32_t account_count;
    uint32_t seeds;
    uint32_t up_to;
    sessionplay_row rows[SESSIONPLAY_LEVELS];
} sessionplay_summary;

typedef struct sessionplay_work {
    placesim sim;
    placesim_machine machines[SESSIONPLAY_MACHINES];
    placesim_account accounts[SESSIONPLAY_ACCOUNTS];
    placesim_job jobs[SESSIONPLAY_JOBS];
    placesim_session_job meta[SESSIONPLAY_JOBS];
    placesim_job sorted_jobs[SESSIONPLAY_JOBS];
    placesim_session_job sorted_meta[SESSIONPLAY_JOBS];
    uint32_t order[SESSIONPLAY_JOBS];
    uint32_t inverse[SESSIONPLAY_JOBS];
    uint32_t job_count;
    uint64_t sim_steps;
    placesim_sessions sessions;
    placesim_plan plan;
    placesim_result result;
    uint32_t lane_first[SESSIONPLAY_SESSIONS + 1];
    uint64_t lane_alone_ms[SESSIONPLAY_SESSIONS];
    char line[SESSIONPLAY_LINE_BYTES];
} sessionplay_work;

typedef struct sessionplay_input {
    const sessionplay_machines *machines;
    const sessionplay_profiles *profiles;
    uint32_t seeds;
} sessionplay_input;

typedef enum { SESSIONPLAY_OK = 0, SESSIONPLAY_E_LIMIT, SESSIONPLAY_E_WRITE } sessionplay_rc;

uint32_t sessionplay_read_machines(core_str_t text, sessionplay_machines *machines);
uint32_t sessionplay_read_profiles(core_str_t text, sessionplay_profiles *profiles);
sessionplay_rc sessionplay_run(sessionplay_work *work, const sessionplay_input *input, sessionplay_summary *summary);
bool sessionplay_write_summary(const sessionplay_summary *summary, char *line_buf, size_t line_cap, const sessionplay_out *out);
const char *sessionplay_dimension_name(placesim_dimension dimension);

#endif
