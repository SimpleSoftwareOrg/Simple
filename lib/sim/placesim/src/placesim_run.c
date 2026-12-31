#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/placesim/src/placesim_internal.h"

static bool machine_holds(const placesim_machine *machine) {
    return machine->size.processor_milli >= PLACESIM_CORES_LEAST_MILLI && machine->speed_milli >= PLACESIM_SPEED_LEAST_MILLI &&
           machine->speed_milli <= PLACESIM_SPEED_MOST_MILLI;
}

static bool job_holds(const placesim_plan *plan, uint32_t index) {
    const placesim_job *job = &plan->jobs[index];
    if (job->truth.run_ms == DEMAND_UNKNOWN || job->truth.processor_ms == DEMAND_UNKNOWN) return false;
    return job->asked_ms <= PLACESIM_LATEST_MS && (index == 0 || job->asked_ms >= plan->jobs[index - 1u].asked_ms);
}

static placesim_rc check(const placesim_plan *plan) {
    uint64_t work_ms = 0;
    if (plan->machine_count > PLACESIM_MACHINES) return PLACESIM_E_MACHINE;
    for (uint32_t index = 0; index < plan->machine_count; index++) {
        if (!machine_holds(&plan->machines[index])) return PLACESIM_E_MACHINE;
    }
    if (plan->job_count > PLACESIM_JOBS) return PLACESIM_E_JOB;
    for (uint32_t index = 0; index < plan->job_count; index++) {
        if (!job_holds(plan, index)) return PLACESIM_E_JOB;
        work_ms += (uint64_t)plan->jobs[index].truth.run_ms + plan->jobs[index].truth.processor_ms;
    }
    return work_ms > PLACESIM_WORK_MOST_MS || !placesim_moving_holds(plan) || !placesim_sessions_holds(plan) ? PLACESIM_E_JOB
                                                                                                              : PLACESIM_OK;
}

static uint32_t larger(uint32_t left, uint32_t right) {
    return left > right ? left : right;
}

static void start(placesim *sim, const placesim_plan *plan) {
    memset(sim, 0, offsetof(placesim, kept));
    if (plan->moving != NULL) memset(sim->kept, 0, sizeof sim->kept);
    memset(sim->jobs, 0, plan->job_count * sizeof sim->jobs[0]);
    sim->plan = plan;
    sim->now_ms = plan->jobs[0].asked_ms;
    for (uint32_t index = 0; index < plan->machine_count; index++) {
        const demand_claim *size = &plan->machines[index].size;
        sim->seen[index] = (placerule_machine){.size = *size, .speed_milli = plan->machines[index].speed_milli, .open = true};
        sim->hosts[index] = (placesim_host){.next_end_ms = PLACESIM_NEVER, .first = PLACESIM_NO_JOB, .held_first = PLACESIM_NO_JOB};
        sim->largest_memory_kib = larger(sim->largest_memory_kib, size->memory_kib);
        sim->largest_space_kib = larger(sim->largest_space_kib, size->space_kib);
        sim->fastest_milli = larger(sim->fastest_milli, plan->machines[index].speed_milli);
    }
    for (uint32_t job = 0; job < plan->job_count; job++) {
        sim->jobs[job].allowed_memory_kib = DEMAND_UNKNOWN;
        sim->jobs[job].allowed_space_kib = DEMAND_UNKNOWN;
    }
    placesim_sessions_start(sim);
}

static uint64_t next_event_ms(const placesim *sim) {
    uint64_t next = PLACESIM_NEVER;
    if (sim->asked < sim->plan->job_count) next = sim->plan->jobs[sim->asked].asked_ms;
    for (uint32_t index = 0; index < sim->plan->machine_count; index++) {
        const placesim_host *host = &sim->hosts[index];
        next = placesim_smaller(next, host->next_end_ms);
        next = placesim_smaller(next, placesim_sessions_next_peak_ms(sim, index));
        if (sim->waiting_count == 0 || host->held_first == PLACESIM_NO_JOB) continue;
        next = placesim_smaller(next, sim->jobs[host->held_first].until_ms);
    }
    return next;
}

static uint64_t next_ms(placesim *sim) {
    uint64_t next = next_event_ms(sim);
    return placesim_smaller(next, placesim_accounts_next_ms(sim, next));
}

static void pass_time(placesim *sim, uint64_t next) {
    uint64_t span_ms = next - sim->now_ms;
    for (uint32_t index = 0; index < sim->plan->machine_count; index++) {
        placesim_host *host = &sim->hosts[index];
        host->busy_permille_ms += host->busy * span_ms;
        if (host->idle_while_fitting) sim->result.idle_while_fitting_ms += span_ms;
    }
    sim->now_ms = next;
}

static void step(placesim *sim) {
    const placesim_plan *plan = sim->plan;
    for (uint32_t index = 0; index < plan->machine_count; index++) placesim_end_due(sim, index);
    for (uint32_t index = 0; index < plan->machine_count; index++) placesim_release_due(sim, index);
    while (sim->asked < plan->job_count && plan->jobs[sim->asked].asked_ms <= sim->now_ms) {
        placesim_enter(sim, sim->asked);
        sim->asked++;
    }
    placesim_place(sim);
}

placesim_rc placesim_run(placesim *sim, const placesim_plan *plan, placesim_result *result) {
    placesim_rc checked = check(plan);
    memset(result, 0, sizeof *result);
    memset(&sim->loads, 0, sizeof sim->loads);
    memset(&sim->session_loads, 0, sizeof sim->session_loads);
    sim->steps = 0;
    if (checked != PLACESIM_OK || plan->job_count == 0) return checked;
    start(sim, plan);
    for (uint64_t next = next_ms(sim); next != PLACESIM_NEVER; next = next_ms(sim)) {
        sim->steps++;
        pass_time(sim, next);
        step(sim);
    }
    placesim_finish(sim, result);
    return PLACESIM_OK;
}
