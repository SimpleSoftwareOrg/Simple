#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/placerule/placerule.h"
#include "lib/ds/sessioncast/sessioncast.h"

demand_session sessioncast_session_of(const sessioncast_answer *answer) {
    const sessioncast_forecast *of = answer->of;
    demand rest = {.run_ms = of[SESSIONCAST_TIME_MS].middle,
                   .processor_ms = of[SESSIONCAST_PROCESSOR_MS].middle,
                   .memory_kib = of[SESSIONCAST_REST_KIB].middle,
                   .space_kib = of[SESSIONCAST_SPACE_KIB].middle,
                   .disk_operations = DEMAND_UNKNOWN,
                   .disk_kib = of[SESSIONCAST_WRITTEN_KIB].middle,
                   .network_kib = DEMAND_UNKNOWN,
                   .safe_memory_kib = of[SESSIONCAST_REST_KIB].careful,
                   .safe_space_kib = of[SESSIONCAST_SPACE_KIB].careful};
    return (demand_session){.rest = rest, .safe_peak_kib = of[SESSIONCAST_PEAK_KIB].careful};
}

static bool memory_of(demand_session session, placerule_job *job) {
    demand_claim claim;
    session.rest.safe_space_kib = 0;
    if (!demand_session_of(&session, &claim, &job->burst_kib)) return false;
    job->claim = (demand_claim){.memory_kib = claim.memory_kib};
    return true;
}

static void book(placerule_machine *machine, const placerule_job *job) {
    uint32_t smaller = machine->burst_kib[0] <= machine->burst_kib[1] ? 0 : 1;
    machine->booked.memory_kib += job->claim.memory_kib;
    if (job->burst_kib > machine->burst_kib[smaller]) machine->burst_kib[smaller] = job->burst_kib;
}

uint32_t sessioncast_fit(const sessioncast_mix *mix) {
    placerule_machine machine = {.size = {.memory_kib = mix->memory_kib}, .open = true};
    uint32_t fitting = 0;
    for (; mix->count > 0 && fitting < mix->most; fitting++) {
        placerule_job job = {.number = fitting};
        if (!memory_of(mix->sessions[fitting % mix->count], &job)) return fitting;
        if (placerule_fits(&machine, &job) != PLACERULE_FITS) return fitting;
        book(&machine, &job);
    }
    return fitting;
}
