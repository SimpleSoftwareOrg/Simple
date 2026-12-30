#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/placesim/src/placesim_internal.h"

enum { BEYOND_CORES = 30, PERCENT = 100, STOPPED_RUN_PARTS = 2 };

static uint32_t clipped(uint64_t amount) {
    return placesim_smaller(amount, UINT32_MAX) & UINT32_MAX;
}

static uint64_t rate_of(uint64_t threads, const placesim_machine *machine) {
    uint64_t cores = machine->size.processor_milli;
    uint64_t full = (uint64_t)machine->speed_milli * PLACESIM_WHOLE;
    uint64_t rate;
    if (threads <= cores) return full;
    rate = full * (cores + placesim_smaller(threads - cores, cores) * BEYOND_CORES / PERCENT) / threads;
    return rate == 0 ? 1 : rate;
}

static void advance(placesim *sim, placesim_host *host) {
    uint64_t span_ms = sim->now_ms - host->counted_ms;
    host->counted_ms = sim->now_ms;
    for (uint32_t job = host->first; job != PLACESIM_NO_JOB; job = sim->jobs[job].next) {
        placesim_state *state = &sim->jobs[job];
        uint64_t *left = state->phase == PLACESIM_BRINGS_FILES ? &state->files_left : &state->left;
        *left -= placesim_smaller(*left, state->rate * span_ms);
        sim->loads.disk_lost_ms += span_ms * state->disk_loss / PLACESIM_MILLION;
    }
}

static void book(placerule_machine *seen, const demand_claim *claim) {
    demand_claim *booked = &seen->booked;
    const demand_claim *size = &seen->size;
    booked->memory_kib = clipped((uint64_t)booked->memory_kib + claim->memory_kib);
    booked->space_kib = clipped((uint64_t)booked->space_kib + claim->space_kib);
    booked->processor_milli = clipped(booked->processor_milli + placesim_smaller(claim->processor_milli, size->processor_milli));
    booked->disk_operations_per_s =
        clipped(booked->disk_operations_per_s + placesim_smaller(claim->disk_operations_per_s, size->disk_operations_per_s));
    booked->network_kib_per_s = clipped(booked->network_kib_per_s + placesim_smaller(claim->network_kib_per_s, size->network_kib_per_s));
    seen->running++;
}

static uint64_t threads_of(const placesim *sim, uint32_t job) {
    const demand *truth = &sim->plan->jobs[job].truth;
    if (sim->jobs[job].phase != PLACESIM_RUNS) return 0;
    return (uint64_t)truth->processor_ms * PLACESIM_WHOLE / placesim_run_of(truth);
}

static uint64_t needed_ms(const placesim_state *state) {
    uint64_t left = state->phase == PLACESIM_BRINGS_FILES ? state->files_left : state->left;
    if (state->phase == PLACESIM_WAITS_FOR_BUILD || state->phase == PLACESIM_WAITS_FOR_FILES) return PLACESIM_NEVER;
    return state->rate == 0 ? PLACESIM_NEVER : (left + state->rate - 1u) / state->rate;
}

static void pace_all(placesim *sim, uint32_t machine) {
    placesim_host *host = &sim->hosts[machine];
    uint64_t cores = sim->plan->machines[machine].size.processor_milli;
    uint64_t least_ms = PLACESIM_NEVER;
    uint64_t used = 0;
    for (uint32_t job = host->first; job != PLACESIM_NO_JOB; job = sim->jobs[job].next) {
        placesim_pace_job(sim, machine, job);
        used += threads_of(sim, job) * sim->jobs[job].share / PLACESIM_MILLION;
        least_ms = placesim_smaller(least_ms, needed_ms(&sim->jobs[job]));
    }
    host->busy = placesim_smaller(used, cores) * PLACESIM_WHOLE / cores;
    host->next_end_ms = least_ms == PLACESIM_NEVER ? PLACESIM_NEVER : sim->now_ms + least_ms;
}

void placesim_pause_job(placesim *sim, uint32_t job) {
    placesim_state *state = &sim->jobs[job];
    uint32_t machine = state->machine;
    if (machine == PLACESIM_NO_JOB) return;
    advance(sim, &sim->hosts[machine]);
    if (state->phase != PLACESIM_WAITS_FOR_BUILD) state->paused_phase = state->phase;
    state->phase = PLACESIM_WAITS_FOR_BUILD;
    placesim_files_after_pause(sim, machine, job);
    placesim_refresh(sim, machine);
}

void placesim_resume_job(placesim *sim, uint32_t job) {
    placesim_state *state = &sim->jobs[job];
    uint32_t machine = state->machine;
    if (machine == PLACESIM_NO_JOB || state->phase != PLACESIM_WAITS_FOR_BUILD) return;
    advance(sim, &sim->hosts[machine]);
    state->phase = state->paused_phase;
    if (state->phase == PLACESIM_WAITS_FOR_BUILD) state->phase = PLACESIM_RUNS;
    placesim_files_after_resume(sim, machine, job);
    placesim_refresh(sim, machine);
}

void placesim_refresh(placesim *sim, uint32_t machine) {
    placesim_host *host = &sim->hosts[machine];
    placerule_machine *seen = &sim->seen[machine];
    uint64_t threads = 0;
    seen->booked = (demand_claim){0};
    seen->running = 0;
    seen->held_space_kib = clipped(host->held_kib);
    for (uint32_t job = host->first; job != PLACESIM_NO_JOB; job = sim->jobs[job].next) {
        book(seen, &sim->jobs[job].claim);
        threads += threads_of(sim, job);
    }
    host->rate = rate_of(threads, &sim->plan->machines[machine]);
    placesim_sessions_update_bursts(sim, machine);
    placesim_share_out(sim, machine);
    pace_all(sim, machine);
    placesim_files_make_room(sim, machine);
}

static bool passes(uint32_t used, uint32_t claimed) {
    return used != DEMAND_UNKNOWN && used > claimed;
}

static placesim_stop stop_of(const demand *truth, const demand_claim *claim) {
    if (passes(truth->memory_kib, claim->memory_kib)) return PLACESIM_STOPPED_FOR_MEMORY;
    return passes(truth->space_kib, claim->space_kib) ? PLACESIM_STOPPED_FOR_SPACE : PLACESIM_ENDED;
}

static void count_wait(placesim *sim, placesim_state *state, uint64_t asked_ms) {
    uint64_t wait_ms = sim->now_ms - asked_ms;
    if (!state->started && wait_ms > sim->result.longest_wait_ms) sim->result.longest_wait_ms = wait_ms;
    state->started = true;
}

static bool above_size(const placerule_machine *seen) {
    return seen->booked.memory_kib > seen->size.memory_kib ||
           (uint64_t)seen->booked.space_kib + seen->held_space_kib > seen->size.space_kib;
}

void placesim_begin(placesim *sim, uint32_t machine, const placerule_job *job) {
    const placesim_job *plan = &sim->plan->jobs[job->number];
    placesim_state *state = &sim->jobs[job->number];
    placesim_host *host = &sim->hosts[machine];
    advance(sim, host);
    sim->accounts_counted = false;
    state->claim = job->claim;
    state->stop = stop_of(&plan->truth, &job->claim);
    if (state->stop == PLACESIM_ENDED && placesim_sessions_peak_passes(sim, job->number)) {
        state->stop = PLACESIM_STOPPED_FOR_MEMORY;
    }
    state->left = (uint64_t)placesim_run_of(&plan->truth) * PLACESIM_MILLION / (state->stop == PLACESIM_ENDED ? 1u : STOPPED_RUN_PARTS);
    state->next = host->first;
    host->first = job->number;
    placesim_files_begin(sim, machine, job->number);
    placesim_sessions_begin(sim, machine, job->number);
    count_wait(sim, state, plan->asked_ms);
    placesim_refresh(sim, machine);
    if (above_size(&sim->seen[machine])) sim->result.booked_above_size++;
}

static void hold(placesim *sim, uint32_t machine, uint32_t job) {
    placesim_host *host = &sim->hosts[machine];
    placesim_state *state = &sim->jobs[job];
    uint32_t used_kib = sim->plan->jobs[job].truth.space_kib;
    state->held_kib = used_kib == DEMAND_UNKNOWN ? state->claim.space_kib : used_kib;
    state->until_ms = sim->now_ms + (uint64_t)sim->plan->machines[machine].held_s * PLACESIM_WHOLE;
    state->next = PLACESIM_NO_JOB;
    if (host->held_first == PLACESIM_NO_JOB) host->held_first = job;
    else sim->jobs[host->held_last].next = job;
    host->held_last = job;
    host->held_kib += state->held_kib;
}

static bool memory_again(placesim *sim, uint32_t job) {
    placesim_state *state = &sim->jobs[job];
    uint64_t allowed_kib = (uint64_t)state->claim.memory_kib + state->burst_kib;
    bool rest = passes(sim->plan->jobs[job].truth.memory_kib, state->claim.memory_kib);
    bool peak = placesim_sessions_peak_passes(sim, job);
    if (rest) state->allowed_memory_kib = state->claim.memory_kib;
    if (peak) state->allowed_peak_kib = clipped(allowed_kib);
    return !(rest && state->claim.memory_kib >= sim->largest_memory_kib) && !(peak && allowed_kib >= sim->largest_memory_kib);
}

static bool space_again(placesim *sim, uint32_t job) {
    placesim_state *state = &sim->jobs[job];
    state->allowed_space_kib = state->claim.space_kib;
    return state->claim.space_kib < sim->largest_space_kib;
}

static void again(placesim *sim, uint32_t job) {
    bool memory = sim->jobs[job].stop == PLACESIM_STOPPED_FOR_MEMORY;
    sim->result.stopped++;
    if (memory ? memory_again(sim, job) : space_again(sim, job)) {
        placesim_enter(sim, job);
        return;
    }
    sim->result.never_fits++;
    placesim_sessions_job_never_fits(sim, job);
}

static void end(placesim *sim, uint32_t machine, uint32_t job) {
    placesim_state *state = &sim->jobs[job];
    placesim_end news = {sim->now_ms, job, machine, state->stop};
    placesim_files_end(sim, machine, job);
    placesim_sessions_end(sim, job);
    sim->plan->prognosis.ended(sim->plan->prognosis.context, &news);
    if (state->stop != PLACESIM_ENDED) {
        again(sim, job);
        return;
    }
    state->ended = true;
    state->answer_ms = sim->now_ms - sim->plan->jobs[job].asked_ms;
    sim->result.ended++;
    hold(sim, machine, job);
}

static bool job_ready_to_end(placesim *sim, uint32_t job) {
    placesim_state *state = &sim->jobs[job];
    if (state->left > 0) return false;
    if (placesim_sessions_waits_for_builds(sim, job)) {
        if (state->phase != PLACESIM_WAITS_FOR_BUILD) state->paused_phase = state->phase;
        state->phase = PLACESIM_WAITS_FOR_BUILD;
        return false;
    }
    return true;
}

void placesim_end_due(placesim *sim, uint32_t machine) {
    placesim_host *host = &sim->hosts[machine];
    uint32_t *link = &host->first;
    uint64_t peak_ms = placesim_sessions_next_peak_ms(sim, machine);
    if (host->next_end_ms > sim->now_ms && peak_ms > sim->now_ms) return;
    advance(sim, host);
    placesim_sessions_fire_peaks(sim, machine);
    placesim_files_arrive(sim, machine);
    while (*link != PLACESIM_NO_JOB) {
        uint32_t job = *link;
        if (!job_ready_to_end(sim, job)) {
            link = &sim->jobs[job].next;
            continue;
        }
        *link = sim->jobs[job].next;
        end(sim, machine, job);
    }
    placesim_release_due(sim, machine);
    placesim_refresh(sim, machine);
}

void placesim_release_due(placesim *sim, uint32_t machine) {
    placesim_host *host = &sim->hosts[machine];
    while (host->held_first != PLACESIM_NO_JOB && sim->jobs[host->held_first].until_ms <= sim->now_ms) {
        host->held_kib -= sim->jobs[host->held_first].held_kib;
        host->held_first = sim->jobs[host->held_first].next;
    }
    sim->seen[machine].held_space_kib = clipped(host->held_kib);
}
