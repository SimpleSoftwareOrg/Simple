#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/placesim/src/placesim_internal.h"

enum { WHOLE_MS = PLACESIM_WHOLE * PLACESIM_WHOLE, BEYOND_CORES = 30, PERCENT = 100 };

static uint32_t clipped(uint64_t amount) {
    return placesim_smaller(amount, UINT32_MAX) & UINT32_MAX;
}

static uint32_t run_of(const demand *truth) {
    return truth->run_ms == 0 ? 1 : truth->run_ms;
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
        sim->jobs[job].left -= placesim_smaller(sim->jobs[job].left, host->rate * span_ms);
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

static void refresh(placesim *sim, uint32_t machine) {
    placesim_host *host = &sim->hosts[machine];
    placerule_machine *seen = &sim->seen[machine];
    uint64_t least = UINT64_MAX;
    uint64_t threads = 0;
    seen->booked = (demand_claim){0};
    seen->running = 0;
    seen->held_space_kib = clipped(host->held_kib);
    for (uint32_t job = host->first; job != PLACESIM_NO_JOB; job = sim->jobs[job].next) {
        const demand *truth = &sim->plan->jobs[job].truth;
        book(seen, &sim->jobs[job].claim);
        threads += (uint64_t)truth->processor_ms * PLACESIM_WHOLE / run_of(truth);
        least = placesim_smaller(least, sim->jobs[job].left);
    }
    host->rate = rate_of(threads, &sim->plan->machines[machine]);
    host->busy = placesim_smaller(threads, seen->size.processor_milli) * PLACESIM_WHOLE / seen->size.processor_milli;
    host->next_end_ms = seen->running == 0 ? PLACESIM_NEVER : sim->now_ms + (least + host->rate - 1u) / host->rate;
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
    state->claim = job->claim;
    state->stop = stop_of(&plan->truth, &job->claim);
    state->left = (uint64_t)run_of(&plan->truth) * WHOLE_MS / (state->stop == PLACESIM_ENDED ? 1u : 2u);
    state->next = host->first;
    host->first = job->number;
    count_wait(sim, state, plan->asked_ms);
    refresh(sim, machine);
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

static void again(placesim *sim, uint32_t job) {
    placesim_state *state = &sim->jobs[job];
    bool memory = state->stop == PLACESIM_STOPPED_FOR_MEMORY;
    sim->result.stopped++;
    if (memory) state->allowed_memory_kib = state->claim.memory_kib;
    else state->allowed_space_kib = state->claim.space_kib;
    if (memory ? state->claim.memory_kib >= sim->largest_memory_kib : state->claim.space_kib >= sim->largest_space_kib) {
        sim->result.never_fits++;
        return;
    }
    placesim_enter(sim, job);
}

static void end(placesim *sim, uint32_t machine, uint32_t job) {
    placesim_state *state = &sim->jobs[job];
    placesim_end news = {sim->now_ms, job, machine, state->stop};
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

void placesim_end_due(placesim *sim, uint32_t machine) {
    placesim_host *host = &sim->hosts[machine];
    uint32_t *link = &host->first;
    if (host->next_end_ms > sim->now_ms) return;
    advance(sim, host);
    while (*link != PLACESIM_NO_JOB) {
        uint32_t job = *link;
        if (sim->jobs[job].left > 0) {
            link = &sim->jobs[job].next;
            continue;
        }
        *link = sim->jobs[job].next;
        end(sim, machine, job);
    }
    refresh(sim, machine);
}

void placesim_release_due(placesim *sim, uint32_t machine) {
    placesim_host *host = &sim->hosts[machine];
    while (host->held_first != PLACESIM_NO_JOB && sim->jobs[host->held_first].until_ms <= sim->now_ms) {
        host->held_kib -= sim->jobs[host->held_first].held_kib;
        host->held_first = sim->jobs[host->held_first].next;
    }
    sim->seen[machine].held_space_kib = clipped(host->held_kib);
}
