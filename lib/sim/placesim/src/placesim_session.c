#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/sim/placesim/src/placesim_internal.h"

enum { EDGES_OF_A_PEAK = 2, PEAK_GROWTH = 2 };

static uint32_t raised_peak(uint32_t safe_kib, uint32_t allowed_kib, uint32_t largest_kib) {
    uint64_t least_kib = allowed_kib == 0 ? 1u : PEAK_GROWTH * (uint64_t)allowed_kib;
    if (safe_kib == DEMAND_UNKNOWN) return safe_kib;
    if (least_kib > largest_kib) least_kib = largest_kib;
    return safe_kib > least_kib ? safe_kib : least_kib & UINT32_MAX;
}

static bool account_holds(const placesim_account *account) {
    if (account->room.window_count == 0 || account->room.window_count > ACCOUNTROOM_WINDOWS) return false;
    for (uint32_t index = 0; index < account->room.window_count; index++) {
        if (account->room.window[index].length_us > ACCOUNTROOM_LENGTH_MOST_US) return false;
    }
    return true;
}

static bool peak_timing_holds(const placesim_session_job *meta) {
    uint64_t span_ms;
    if (meta->peak_count > PLACESIM_SESSION_PEAKS) return false;
    if (meta->peak_count == 0) return true;
    span_ms = (uint64_t)(meta->peak_count - 1u) * meta->peak_period_ms;
    if (span_ms > PLACESIM_LATEST_MS || meta->peak_start_ms > PLACESIM_LATEST_MS - span_ms) return false;
    return meta->peak_duration_ms <= PLACESIM_LATEST_MS - (meta->peak_start_ms + span_ms);
}

static bool session_job_holds(const placesim_sessions *sessions, uint32_t job) {
    const placesim_session_job *meta = &sessions->jobs[job];
    if (meta->kind >= ACCOUNTROOM_KINDS) return false;
    if (meta->account != PLACESIM_SESSION_NO_ACCOUNT && meta->account >= sessions->account_count) return false;
    if (meta->parent_job != PLACESIM_SESSION_NO_PARENT) {
        if (meta->is_session || meta->parent_job >= job || !sessions->jobs[meta->parent_job].is_session) return false;
    }
    if (meta->is_session && !peak_timing_holds(meta)) return false;
    return true;
}

static bool accounts_list_holds(const placesim_sessions *sessions) {
    if (sessions->account_count > PLACESIM_SESSION_ACCOUNTS) return false;
    if (sessions->account_count > 0 && sessions->accounts == NULL) return false;
    for (uint32_t index = 0; index < sessions->account_count; index++) {
        if (!account_holds(&sessions->accounts[index])) return false;
    }
    return true;
}

bool placesim_sessions_holds(const placesim_plan *plan) {
    const placesim_sessions *sessions = plan->sessions;
    if (sessions == NULL) return true;
    if (!accounts_list_holds(sessions)) return false;
    if (plan->job_count > 0 && sessions->jobs == NULL) return false;
    for (uint32_t job = 0; job < plan->job_count; job++) {
        if (!session_job_holds(sessions, job)) return false;
    }
    return true;
}

void placesim_sessions_start(placesim *sim) {
    const placesim_sessions *sessions = sim->plan->sessions;
    for (uint32_t job = 0; job < sim->plan->job_count; job++) {
        sim->jobs[job].allowed_peak_kib = DEMAND_UNKNOWN;
        sim->jobs[job].machine = PLACESIM_NO_JOB;
        sim->jobs[job].next_peak_ms = PLACESIM_NEVER;
    }
    if (sessions == NULL) return;
    for (uint32_t index = 0; index < sessions->account_count; index++) sim->accounts[index].view = sessions->accounts[index].room;
    for (uint32_t job = 0; job < sim->plan->job_count; job++) {
        uint32_t parent = sessions->jobs[job].parent_job;
        if (parent != PLACESIM_SESSION_NO_PARENT) sim->jobs[parent].builds_total++;
    }
}

bool placesim_sessions_is_session(const placesim *sim, uint32_t job) {
    return sim->plan->sessions != NULL && sim->plan->sessions->jobs[job].is_session;
}

bool placesim_sessions_enter(placesim *sim, uint32_t job, demand *expected, placerule_job *place) {
    const placesim_session_job *meta = &sim->plan->sessions->jobs[job];
    placesim_state *state = &sim->jobs[job];
    demand_session session = {.rest = *expected, .safe_peak_kib = meta->safe_peak_kib};
    if (state->allowed_peak_kib != DEMAND_UNKNOWN) {
        session.safe_peak_kib = raised_peak(meta->safe_peak_kib, state->allowed_peak_kib, sim->largest_memory_kib);
    }
    if (!demand_session_of(&session, &place->claim, &place->burst_kib)) return false;
    state->burst_kib = place->burst_kib;
    return true;
}

void placesim_sessions_job_entered(placesim *sim, uint32_t job) {
    uint32_t parent;
    placesim_state *state = &sim->jobs[job];
    if (sim->plan->sessions == NULL || state->build_counted) return;
    parent = sim->plan->sessions->jobs[job].parent_job;
    if (parent == PLACESIM_SESSION_NO_PARENT) return;
    state->build_counted = true;
    sim->jobs[parent].builds_active++;
    placesim_pause_job(sim, parent);
}

static void finish_child_build(placesim *sim, uint32_t job) {
    uint32_t parent = sim->plan->sessions->jobs[job].parent_job;
    placesim_state *state = &sim->jobs[job];
    placesim_state *parent_state;
    if (parent == PLACESIM_SESSION_NO_PARENT || !state->build_counted) return;
    state->build_counted = false;
    parent_state = &sim->jobs[parent];
    parent_state->builds_done++;
    parent_state->builds_active--;
    if (parent_state->builds_active == 0 && parent_state->phase == PLACESIM_WAITS_FOR_BUILD &&
        (parent_state->left > 0 || parent_state->builds_done >= parent_state->builds_total)) {
        placesim_resume_job(sim, parent);
    }
}

void placesim_sessions_job_never_fits(placesim *sim, uint32_t job) {
    placesim_state *state = &sim->jobs[job];
    uint32_t parent;
    if (state->never_fit) return;
    state->never_fit = true;
    if (sim->plan->sessions == NULL) return;
    parent = sim->plan->sessions->jobs[job].parent_job;
    if (!state->build_counted && parent != PLACESIM_SESSION_NO_PARENT) {
        state->build_counted = true;
        sim->jobs[parent].builds_active++;
    }
    finish_child_build(sim, job);
}

bool placesim_sessions_parent_ready(const placesim *sim, uint32_t job) {
    uint32_t parent;
    if (sim->plan->sessions == NULL) return true;
    parent = sim->plan->sessions->jobs[job].parent_job;
    if (parent == PLACESIM_SESSION_NO_PARENT) return true;
    return sim->jobs[parent].started || sim->jobs[parent].ended || sim->jobs[parent].never_fit;
}

bool placesim_sessions_is_urgent_build(const placesim *sim, uint32_t job) {
    uint32_t parent;
    if (sim->plan->sessions == NULL) return false;
    parent = sim->plan->sessions->jobs[job].parent_job;
    return parent != PLACESIM_SESSION_NO_PARENT && sim->jobs[parent].machine != PLACESIM_NO_JOB;
}

void placesim_sessions_note_full(placesim *sim, placesim_dimension dimension) {
    if (sim->plan->sessions == NULL || dimension == PLACESIM_DIM_NONE) return;
    sim->session_loads.wait_counts[dimension]++;
    if (sim->session_loads.first_full == PLACESIM_DIM_NONE) {
        sim->session_loads.first_full = dimension;
        sim->session_loads.first_full_ms = sim->now_ms;
    }
}

void placesim_sessions_note_reason(placesim *sim, placerule_reason reason) {
    static const placesim_dimension map[] = {PLACESIM_DIM_NONE,      PLACESIM_DIM_NONE, PLACESIM_DIM_MEMORY,
                                             PLACESIM_DIM_SPACE,     PLACESIM_DIM_PROCESSOR, PLACESIM_DIM_DISK,
                                             PLACESIM_DIM_NETWORK};
    if (reason <= PLACERULE_NETWORK) placesim_sessions_note_full(sim, map[reason]);
}

void placesim_sessions_begin(placesim *sim, uint32_t machine, uint32_t job) {
    placesim_state *state = &sim->jobs[job];
    const placesim_session_job *meta;
    state->machine = machine;
    state->started_ms = sim->now_ms;
    state->peaking = false;
    state->peak_index = 0;
    state->next_peak_ms = PLACESIM_NEVER;
    if (sim->plan->sessions == NULL) return;
    meta = &sim->plan->sessions->jobs[job];
    if (meta->is_session && state->builds_active > 0) {
        if (state->phase != PLACESIM_WAITS_FOR_BUILD) state->paused_phase = state->phase;
        state->phase = PLACESIM_WAITS_FOR_BUILD;
        placesim_files_after_pause(sim, machine, job);
    }
    if (meta->is_session && meta->peak_count > 0) state->next_peak_ms = sim->now_ms + meta->peak_start_ms;
}

static void note_burst(uint32_t burst, uint32_t *first, uint32_t *second) {
    if (burst >= *first) {
        *second = *first;
        *first = burst;
    } else if (burst > *second) {
        *second = burst;
    }
}

void placesim_sessions_update_bursts(placesim *sim, uint32_t machine) {
    placerule_machine *seen = &sim->seen[machine];
    uint32_t first = 0;
    uint32_t second = 0;
    if (sim->plan->sessions == NULL) return;
    for (uint32_t job = sim->hosts[machine].first; job != PLACESIM_NO_JOB; job = sim->jobs[job].next) {
        note_burst(sim->jobs[job].burst_kib, &first, &second);
    }
    seen->burst_kib[0] = first;
    seen->burst_kib[1] = second;
}

bool placesim_sessions_peak_passes(const placesim *sim, uint32_t job) {
    const placesim_session_job *meta;
    if (!placesim_sessions_is_session(sim, job)) return false;
    meta = &sim->plan->sessions->jobs[job];
    if (meta->peak_count == 0 || meta->peak_kib == DEMAND_UNKNOWN) return false;
    return meta->peak_kib > (uint64_t)sim->jobs[job].claim.memory_kib + sim->jobs[job].burst_kib;
}

static uint64_t active_memory_on(const placesim *sim, uint32_t machine) {
    uint64_t total = 0;
    for (uint32_t job = sim->hosts[machine].first; job != PLACESIM_NO_JOB; job = sim->jobs[job].next) {
        const placesim_state *state = &sim->jobs[job];
        const demand *truth = &sim->plan->jobs[job].truth;
        uint32_t rest = truth->memory_kib == DEMAND_UNKNOWN ? state->claim.memory_kib : truth->memory_kib;
        uint32_t peak = sim->plan->sessions->jobs[job].peak_kib;
        total += state->peaking && peak != DEMAND_UNKNOWN ? peak : rest;
    }
    return total;
}

static void finish_peak(placesim_state *state, const placesim_session_job *meta) {
    state->peaking = false;
    state->peak_index++;
    if (state->peak_index < meta->peak_count * EDGES_OF_A_PEAK) {
        uint64_t offset = meta->peak_start_ms + (uint64_t)(state->peak_index / EDGES_OF_A_PEAK) * meta->peak_period_ms;
        state->next_peak_ms = state->started_ms + offset;
        return;
    }
    state->next_peak_ms = PLACESIM_NEVER;
}

static void step_peak(placesim *sim, uint32_t machine, uint32_t job) {
    const placesim_session_job *meta = &sim->plan->sessions->jobs[job];
    placesim_state *state = &sim->jobs[job];
    if ((state->peak_index & 1u) == 0u) {
        state->peaking = true;
        sim->session_loads.peaks_fired++;
        if (active_memory_on(sim, machine) > sim->seen[machine].size.memory_kib) sim->session_loads.peak_above_size++;
        state->peak_index++;
        if (meta->peak_duration_ms > 0) {
            state->next_peak_ms = sim->now_ms + meta->peak_duration_ms;
            return;
        }
    }
    finish_peak(state, meta);
}

void placesim_sessions_fire_peaks(placesim *sim, uint32_t machine) {
    if (sim->plan->sessions == NULL) return;
    for (uint32_t job = sim->hosts[machine].first; job != PLACESIM_NO_JOB; job = sim->jobs[job].next) {
        if (sim->jobs[job].peaking && sim->jobs[job].next_peak_ms <= sim->now_ms) step_peak(sim, machine, job);
    }
    for (uint32_t job = sim->hosts[machine].first; job != PLACESIM_NO_JOB; job = sim->jobs[job].next) {
        while (sim->jobs[job].next_peak_ms <= sim->now_ms) step_peak(sim, machine, job);
    }
}

void placesim_sessions_end(placesim *sim, uint32_t job) {
    placesim_state *state = &sim->jobs[job];
    state->machine = PLACESIM_NO_JOB;
    state->peaking = false;
    state->next_peak_ms = PLACESIM_NEVER;
    if (sim->plan->sessions == NULL) return;
    placesim_account_charge(sim, job);
    if (state->stop != PLACESIM_ENDED) return;
    finish_child_build(sim, job);
    if (sim->plan->sessions->jobs[job].is_session) {
        sim->session_loads.session_ended++;
        sim->session_loads.session_total_ms += sim->now_ms - sim->plan->jobs[job].asked_ms;
    }
}

bool placesim_sessions_waits_for_builds(const placesim *sim, uint32_t job) {
    const placesim_state *state = &sim->jobs[job];
    if (!placesim_sessions_is_session(sim, job) || state->stop != PLACESIM_ENDED) return false;
    return state->builds_done < state->builds_total;
}

uint64_t placesim_sessions_next_peak_ms(const placesim *sim, uint32_t machine) {
    uint64_t next = PLACESIM_NEVER;
    if (sim->plan->sessions == NULL) return PLACESIM_NEVER;
    for (uint32_t job = sim->hosts[machine].first; job != PLACESIM_NO_JOB; job = sim->jobs[job].next) {
        next = placesim_smaller(next, sim->jobs[job].next_peak_ms);
    }
    return next;
}

uint64_t placesim_sessions_stuck(const placesim *sim) {
    uint64_t stuck = 0;
    for (uint32_t machine = 0; machine < sim->plan->machine_count; machine++) {
        for (uint32_t job = sim->hosts[machine].first; job != PLACESIM_NO_JOB; job = sim->jobs[job].next) stuck++;
    }
    return stuck;
}
