#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/sim/placesim/src/placesim_internal.h"

enum { STOPPED_WRITTEN_PARTS = 2 };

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

static void transfer_bringer(placesim *sim, uint32_t machine, uint32_t set, uint32_t to_job) {
    placesim_state *from = &sim->jobs[sim->kept[machine][set - 1u].bringer];
    placesim_state *to = &sim->jobs[to_job];
    to->files_left = from->files_left;
    from->files_left = 0;
    from->paused_phase = PLACESIM_WAITS_FOR_FILES;
    to->phase = PLACESIM_BRINGS_FILES;
    sim->kept[machine][set - 1u].bringer = to_job;
}

static bool bringer_paused(const placesim *sim, uint32_t machine, uint32_t set) {
    const placesim_state *state = &sim->jobs[sim->kept[machine][set - 1u].bringer];
    return state->phase == PLACESIM_WAITS_FOR_BUILD && state->paused_phase == PLACESIM_BRINGS_FILES;
}

void placesim_files_begin(placesim *sim, uint32_t machine, uint32_t job) {
    uint32_t set = set_of(sim, job);
    placesim_state *state = &sim->jobs[job];
    placesim_kept *kept;
    state->phase = PLACESIM_RUNS;
    if (set == 0) return;
    kept = &sim->kept[machine][set - 1u];
    take_or_bring(sim, machine, job);
    kept->users++;
    if (kept->here || state->phase != PLACESIM_RUNS) return;
    if (bringer_paused(sim, machine, set)) transfer_bringer(sim, machine, set, job);
    else state->phase = PLACESIM_WAITS_FOR_FILES;
}

void placesim_files_after_pause(placesim *sim, uint32_t machine, uint32_t job) {
    uint32_t set = set_of(sim, job);
    placesim_kept *kept;
    if (sim->plan->moving == NULL || set == 0) return;
    kept = &sim->kept[machine][set - 1u];
    if (kept->here || kept->bringer != job) return;
    for (uint32_t other = sim->hosts[machine].first; other != PLACESIM_NO_JOB; other = sim->jobs[other].next) {
        if (other != job && set_of(sim, other) == set && sim->jobs[other].phase == PLACESIM_WAITS_FOR_FILES) {
            transfer_bringer(sim, machine, set, other);
            return;
        }
    }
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
        placesim_files_after_resume(sim, machine, job);
    }
}

void placesim_files_after_resume(placesim *sim, uint32_t machine, uint32_t job) {
    placesim_state *state = &sim->jobs[job];
    uint32_t set = set_of(sim, job);
    if (sim->plan->moving == NULL || set == 0) return;
    if (state->phase != PLACESIM_WAITS_FOR_FILES && state->phase != PLACESIM_BRINGS_FILES) return;
    if (sim->kept[machine][set - 1u].here) state->phase = PLACESIM_RUNS;
    else if (state->phase == PLACESIM_WAITS_FOR_FILES && bringer_paused(sim, machine, set)) transfer_bringer(sim, machine, set, job);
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
    sim->loads.written_bytes[machine] += sim->jobs[job].stop == PLACESIM_ENDED ? written : written / STOPPED_WRITTEN_PARTS;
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

static uint64_t files_left_now(const placesim *sim, uint32_t machine, uint32_t bringer) {
    const placesim_state *state = &sim->jobs[bringer];
    uint64_t done = state->rate * (sim->now_ms - sim->hosts[machine].counted_ms);
    return state->files_left - placesim_smaller(state->files_left, done);
}

static uint64_t still_to_come(const placesim *sim, uint32_t machine, uint32_t bringer) {
    return (files_left_now(sim, machine, bringer) + PLACESIM_MILLION - 1u) / PLACESIM_MILLION * PLACESIM_KIB;
}

uint64_t placesim_files_ms(const placesim *sim, uint32_t machine, uint32_t job) {
    uint32_t set = set_of(sim, job);
    const placesim_kept *kept;
    uint64_t rate;
    if (set == 0) return 0;
    kept = &sim->kept[machine][set - 1u];
    if (kept->here) return 0;
    rate = sim->jobs[kept->bringer].rate;
    if (rate == 0) rate = (uint64_t)sim->plan->moving->paces[machine].link_kib_per_s * PLACESIM_WHOLE;
    return (files_left_now(sim, machine, kept->bringer) + rate - 1u) / rate;
}

uint64_t placesim_files_missing(const placesim *sim, uint32_t machine, uint32_t job) {
    uint32_t set = set_of(sim, job);
    const placesim_kept *kept;
    if (set == 0) return 0;
    kept = &sim->kept[machine][set - 1u];
    if (kept->here && (kept->users != 0 || kept->until_ms > sim->now_ms)) return 0;
    return kept->users == 0 ? size_of(sim, set) * PLACESIM_KIB : still_to_come(sim, machine, kept->bringer);
}
