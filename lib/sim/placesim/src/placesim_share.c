#include <stddef.h>
#include <stdint.h>

#include "lib/sim/placesim/src/placesim_internal.h"

static const uint64_t WISH_MOST = 70368744177664u;

static uint64_t capacity_of(const placesim *sim, uint32_t machine, placesim_shared shared) {
    const placesim_pace *pace = &sim->plan->moving->paces[machine];
    if (shared == PLACESIM_OPERATIONS) return pace->disk_operations_per_s;
    return shared == PLACESIM_DISK ? pace->disk_kib_per_s : pace->link_kib_per_s;
}

static uint64_t amount_of(const placesim *sim, uint32_t job, placesim_shared shared) {
    const demand *truth = &sim->plan->jobs[job].truth;
    uint32_t amount = truth->network_kib;
    if (shared == PLACESIM_OPERATIONS) amount = truth->disk_operations;
    if (shared == PLACESIM_DISK) amount = truth->disk_kib;
    return amount == DEMAND_UNKNOWN ? 0 : amount;
}

static uint64_t wish_of(const placesim *sim, uint32_t machine, uint32_t job, placesim_shared shared) {
    placesim_phase phase = sim->jobs[job].phase;
    uint64_t wish = amount_of(sim, job, shared) * sim->hosts[machine].rate / placesim_run_of(&sim->plan->jobs[job].truth);
    if (phase == PLACESIM_RUNS) return placesim_smaller(wish, WISH_MOST);
    if (phase == PLACESIM_WAITS_FOR_FILES || phase == PLACESIM_WAITS_FOR_BUILD || shared != PLACESIM_LINK) return 0;
    return capacity_of(sim, machine, shared) * PLACESIM_WHOLE;
}

static uint32_t share_of(uint64_t wanted, uint64_t per_s) {
    uint64_t capacity = per_s * PLACESIM_WHOLE;
    uint64_t share;
    if (per_s == 0 || wanted <= capacity) return PLACESIM_MILLION;
    share = capacity * PLACESIM_MILLION / wanted;
    return share == 0 ? 1u : core_at_most_u32(share, PLACESIM_MILLION);
}

static void share_one(placesim *sim, uint32_t machine, placesim_shared shared) {
    placesim_host *host = &sim->hosts[machine];
    uint64_t wanted = 0;
    for (uint32_t job = host->first; job != PLACESIM_NO_JOB; job = sim->jobs[job].next) wanted += wish_of(sim, machine, job, shared);
    host->wanted[shared] = wanted;
    host->shares[shared] = share_of(wanted, capacity_of(sim, machine, shared));
}

void placesim_share_out(placesim *sim, uint32_t machine) {
    if (sim->plan->moving == NULL) return;
    share_one(sim, machine, PLACESIM_OPERATIONS);
    share_one(sim, machine, PLACESIM_DISK);
    share_one(sim, machine, PLACESIM_LINK);
}

static uint32_t share_for(const placesim *sim, uint32_t machine, uint32_t job, placesim_shared shared) {
    if (sim->plan->moving == NULL || amount_of(sim, job, shared) == 0) return PLACESIM_MILLION;
    return sim->hosts[machine].shares[shared];
}

static uint32_t lower(uint32_t left, uint32_t right) {
    return left < right ? left : right;
}

static uint64_t at_least_one(uint64_t rate) {
    return rate == 0 ? 1u : rate;
}

static uint64_t bringing_rate(const placesim *sim, uint32_t machine) {
    return capacity_of(sim, machine, PLACESIM_LINK) * sim->hosts[machine].shares[PLACESIM_LINK] / PLACESIM_WHOLE;
}

void placesim_pace_job(placesim *sim, uint32_t machine, uint32_t job) {
    placesim_state *state = &sim->jobs[job];
    uint32_t disk = lower(share_for(sim, machine, job, PLACESIM_OPERATIONS), share_for(sim, machine, job, PLACESIM_DISK));
    uint32_t link = share_for(sim, machine, job, PLACESIM_LINK);
    state->share = lower(disk, link);
    state->disk_loss = 0;
    if (state->phase == PLACESIM_WAITS_FOR_FILES || state->phase == PLACESIM_WAITS_FOR_BUILD) state->rate = 0;
    if (state->phase == PLACESIM_BRINGS_FILES) state->rate = at_least_one(bringing_rate(sim, machine));
    if (state->phase != PLACESIM_RUNS) return;
    state->rate = at_least_one(sim->hosts[machine].rate * state->share / PLACESIM_MILLION);
    if (disk <= link) state->disk_loss = PLACESIM_MILLION - disk;
}

uint64_t placesim_free_link(const placesim *sim, uint32_t machine) {
    uint64_t per_s = capacity_of(sim, machine, PLACESIM_LINK);
    uint64_t capacity = per_s * PLACESIM_WHOLE;
    if (per_s == 0) return PLACESIM_LINK_OPEN;
    return per_s * (capacity * PLACESIM_MILLION / (sim->hosts[machine].wanted[PLACESIM_LINK] + capacity)) / PLACESIM_MILLION * PLACESIM_KIB;
}
