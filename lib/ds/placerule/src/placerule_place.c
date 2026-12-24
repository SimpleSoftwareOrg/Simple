#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/placerule/placerule.h"

static uint32_t at_most(uint32_t wanted, uint32_t most) {
    return wanted < most ? wanted : most;
}

static uint64_t two_largest(const placerule_machine *machine, uint32_t burst_kib) {
    uint32_t smallest = at_most(at_most(machine->burst_kib[0], machine->burst_kib[1]), burst_kib);
    return (uint64_t)machine->burst_kib[0] + machine->burst_kib[1] + burst_kib - smallest;
}

static bool memory_fits(const placerule_machine *machine, const placerule_job *job) {
    uint64_t wanted = (uint64_t)machine->booked.memory_kib + job->claim.memory_kib + two_largest(machine, job->burst_kib);
    return wanted <= machine->size.memory_kib;
}

static bool space_fits(const placerule_machine *machine, const placerule_job *job) {
    uint64_t wanted = (uint64_t)machine->booked.space_kib + machine->held_space_kib + job->claim.space_kib;
    return wanted <= machine->size.space_kib;
}

static bool soft_fits(uint32_t booked, uint32_t claim, uint32_t size) {
    return (uint64_t)booked + at_most(claim, size) <= size;
}

placerule_reason placerule_fits(const placerule_machine *machine, const placerule_job *job) {
    const demand_claim *size = &machine->size;
    const demand_claim *booked = &machine->booked;
    const demand_claim *claim = &job->claim;
    if (!machine->open) return PLACERULE_NOT_OPEN;
    if (!memory_fits(machine, job)) return PLACERULE_MEMORY;
    if (!space_fits(machine, job)) return PLACERULE_SPACE;
    if (!soft_fits(booked->processor_milli, claim->processor_milli, size->processor_milli)) return PLACERULE_PROCESSOR;
    if (!soft_fits(booked->disk_operations_per_s, claim->disk_operations_per_s, size->disk_operations_per_s)) return PLACERULE_DISK;
    if (!soft_fits(booked->network_kib_per_s, claim->network_kib_per_s, size->network_kib_per_s)) return PLACERULE_NETWORK;
    return PLACERULE_FITS;
}

static uint64_t used_after(const placerule_machine *machine, const placerule_job *job) {
    uint32_t size = machine->size.processor_milli;
    return size == 0 ? 1u : (uint64_t)machine->booked.processor_milli + at_most(job->claim.processor_milli, size);
}

static uint64_t whole_of(const placerule_machine *machine) {
    return machine->size.processor_milli == 0 ? 1u : machine->size.processor_milli;
}

static bool less_loaded(const placerule_question *question, uint32_t left, uint32_t right) {
    const placerule_machine *one = &question->machines[left];
    const placerule_machine *other = &question->machines[right];
    return used_after(one, &question->job) * whole_of(other) < used_after(other, &question->job) * whole_of(one);
}

placerule_answer placerule_least_loaded(const placerule_question *question) {
    placerule_answer answer = {PLACERULE_NO_MACHINE, PLACERULE_NOT_OPEN};
    for (uint32_t index = 0; index < question->count; index++) {
        placerule_reason reason = placerule_fits(&question->machines[index], &question->job);
        if (reason == PLACERULE_FITS && (answer.machine == PLACERULE_NO_MACHINE || less_loaded(question, index, answer.machine))) {
            answer.machine = index;
        }
        if (reason > answer.reason) answer.reason = reason;
    }
    if (answer.machine != PLACERULE_NO_MACHINE) answer.reason = PLACERULE_FITS;
    return answer;
}
