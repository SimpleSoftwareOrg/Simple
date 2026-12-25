#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/sim/placesim/src/placesim_internal.h"

static uint32_t set_of(const placesim *sim, uint32_t job) {
    return sim->plan->moving == NULL ? 0 : sim->plan->moving->inputs[job].set;
}

static uint64_t size_of(const placesim *sim, uint32_t set) {
    return sim->plan->moving->set_kib[set - 1u];
}

static void drop(placesim *sim, uint32_t machine, uint32_t set) {
    sim->kept[machine][set - 1u].here = false;
    sim->hosts[machine].unused_kib -= size_of(sim, set);
}

static void bring(placesim *sim, uint32_t machine, uint32_t job) {
    uint32_t set = set_of(sim, job);
    placesim_kept *kept = &sim->kept[machine][set - 1u];
    sim->loads.moved_bytes[machine] += size_of(sim, set) * PLACESIM_KIB;
    kept->bringer = job;
    kept->here = size_of(sim, set) == 0 || sim->plan->moving->paces[machine].link_kib_per_s == 0;
    if (kept->here) return;
    sim->jobs[job].files_left = size_of(sim, set) * PLACESIM_MILLION;
    sim->jobs[job].phase = PLACESIM_BRINGS_FILES;
}

static void take_or_bring(placesim *sim, uint32_t machine, uint32_t job) {
    uint32_t set = set_of(sim, job);
    const placesim_kept *kept = &sim->kept[machine][set - 1u];
    if (kept->users != 0) return;
    if (kept->here && kept->until_ms <= sim->now_ms) drop(sim, machine, set);
    if (kept->here) sim->hosts[machine].unused_kib -= size_of(sim, set);
    else bring(sim, machine, job);
}

void placesim_files_begin(placesim *sim, uint32_t machine, uint32_t job) {
    uint32_t set = set_of(sim, job);
    placesim_state *state = &sim->jobs[job];
    state->phase = PLACESIM_RUNS;
    if (set == 0) return;
    take_or_bring(sim, machine, job);
    sim->kept[machine][set - 1u].users++;
    if (!sim->kept[machine][set - 1u].here && state->phase == PLACESIM_RUNS) state->phase = PLACESIM_WAITS_FOR_FILES;
}

static void note_arrivals(placesim *sim, uint32_t machine) {
    for (uint32_t job = sim->hosts[machine].first; job != PLACESIM_NO_JOB; job = sim->jobs[job].next) {
        const placesim_state *state = &sim->jobs[job];
        if (state->phase == PLACESIM_BRINGS_FILES && state->files_left == 0) sim->kept[machine][set_of(sim, job) - 1u].here = true;
    }
}

void placesim_files_arrive(placesim *sim, uint32_t machine) {
    if (sim->plan->moving == NULL) return;
    note_arrivals(sim, machine);
    for (uint32_t job = sim->hosts[machine].first; job != PLACESIM_NO_JOB; job = sim->jobs[job].next) {
        placesim_state *state = &sim->jobs[job];
        if (state->phase != PLACESIM_RUNS && sim->kept[machine][set_of(sim, job) - 1u].here) state->phase = PLACESIM_RUNS;
    }
}

static void leave_set(placesim *sim, uint32_t machine, uint32_t set) {
    placesim_kept *kept = &sim->kept[machine][set - 1u];
    kept->users--;
    if (kept->users != 0) return;
    kept->until_ms = sim->now_ms + (uint64_t)sim->plan->moving->paces[machine].keep_s * PLACESIM_WHOLE;
    sim->hosts[machine].unused_kib += size_of(sim, set);
}

void placesim_files_end(placesim *sim, uint32_t machine, uint32_t job) {
    uint32_t set = set_of(sim, job);
    uint64_t written;
    if (sim->plan->moving == NULL) return;
    written = (uint64_t)sim->plan->moving->inputs[job].written_kib * PLACESIM_KIB;
    sim->loads.written_bytes[machine] += sim->jobs[job].stop == PLACESIM_ENDED ? written : written / 2u;
    if (set != 0) leave_set(sim, machine, set);
}

static uint32_t oldest_unused(const placesim *sim, uint32_t machine) {
    const placesim_kept *kept = sim->kept[machine];
    uint32_t oldest = 0;
    for (uint32_t set = 1; set <= sim->plan->moving->set_count; set++) {
        if (!kept[set - 1u].here || kept[set - 1u].users != 0) continue;
        if (oldest == 0 || kept[set - 1u].until_ms < kept[oldest - 1u].until_ms) oldest = set;
    }
    return oldest;
}

void placesim_files_make_room(placesim *sim, uint32_t machine) {
    const placesim_host *host = &sim->hosts[machine];
    const placerule_machine *seen = &sim->seen[machine];
    uint64_t taken_kib = seen->booked.space_kib + host->held_kib;
    while (host->unused_kib != 0 && taken_kib + host->unused_kib > seen->size.space_kib) {
        drop(sim, machine, oldest_unused(sim, machine));
    }
}

static uint64_t still_to_come(const placesim *sim, uint32_t machine, uint32_t bringer) {
    const placesim_state *state = &sim->jobs[bringer];
    uint64_t done = state->rate * (sim->now_ms - sim->hosts[machine].counted_ms);
    uint64_t left = state->files_left - placesim_smaller(state->files_left, done);
    return (left + PLACESIM_MILLION - 1u) / PLACESIM_MILLION * PLACESIM_KIB;
}

uint64_t placesim_files_missing(const placesim *sim, uint32_t machine, uint32_t job) {
    uint32_t set = set_of(sim, job);
    const placesim_kept *kept;
    if (set == 0) return 0;
    kept = &sim->kept[machine][set - 1u];
    if (kept->here && (kept->users != 0 || kept->until_ms > sim->now_ms)) return 0;
    return kept->users == 0 ? size_of(sim, set) * PLACESIM_KIB : still_to_come(sim, machine, kept->bringer);
}
