#include "lib/ds/placerule/tests/placerule_kit.h"

typedef bool holds_against(const placerule_question *question, uint32_t chosen, uint32_t other);

placerule_machine kit_machine(void) {
    return (placerule_machine){
        .size = {.processor_milli = 12000, .memory_kib = 1000, .space_kib = 500, .disk_operations_per_s = 400, .network_kib_per_s = 300},
        .open = true,
    };
}

placerule_job placerule_kit_job(void) {
    return (placerule_job){
        .number = 1,
        .processor_ms = 1000,
        .claim = {.processor_milli = 2000, .memory_kib = 100, .space_kib = 50, .disk_operations_per_s = 40, .network_kib_per_s = 30},
    };
}

static uint64_t plain_bursts(const placerule_machine *machine, uint32_t burst_kib) {
    uint64_t first = machine->burst_kib[0];
    uint64_t second = machine->burst_kib[1];
    uint64_t best = first + second;
    if (first + burst_kib > best) best = first + burst_kib;
    if (second + burst_kib > best) best = second + burst_kib;
    return best;
}

static bool plain_soft(uint64_t booked, uint64_t claim, uint64_t size) {
    if (claim >= size) return booked == 0;
    return booked + claim <= size;
}

placerule_reason kit_plain_fits(const placerule_machine *machine, const placerule_job *job) {
    const demand_claim *size = &machine->size;
    const demand_claim *booked = &machine->booked;
    uint64_t memory = plain_bursts(machine, job->burst_kib) + booked->memory_kib + job->claim.memory_kib;
    uint64_t space = (uint64_t)machine->held_space_kib + booked->space_kib + job->claim.space_kib;
    placerule_reason reason = PLACERULE_FITS;
    if (!plain_soft(booked->network_kib_per_s, job->claim.network_kib_per_s, size->network_kib_per_s)) reason = PLACERULE_NETWORK;
    if (!plain_soft(booked->disk_operations_per_s, job->claim.disk_operations_per_s, size->disk_operations_per_s)) reason = PLACERULE_DISK;
    if (!plain_soft(booked->processor_milli, job->claim.processor_milli, size->processor_milli)) reason = PLACERULE_PROCESSOR;
    if (space > size->space_kib) reason = PLACERULE_SPACE;
    if (memory > size->memory_kib) reason = PLACERULE_MEMORY;
    return machine->open ? reason : PLACERULE_NOT_OPEN;
}

static uint64_t plain_used(const placerule_machine *machine, uint64_t claim) {
    uint64_t used = machine->booked.processor_milli + claim;
    return used > machine->size.processor_milli ? machine->size.processor_milli : used;
}

static bool not_better(const placerule_question *question, uint32_t chosen, uint32_t other) {
    const placerule_machine *best = &question->machines[chosen];
    const placerule_machine *machine = &question->machines[other];
    uint64_t claim = question->job.claim.processor_milli;
    uint64_t best_size = best->size.processor_milli;
    uint64_t size = machine->size.processor_milli;
    uint64_t best_used = best_size == 0 ? 1u : plain_used(best, claim);
    uint64_t used = size == 0 ? 1u : plain_used(machine, claim);
    if (best_size == 0) best_size = 1;
    if (size == 0) size = 1;
    return used * best_size > best_used * size || (used * best_size == best_used * size && chosen <= other);
}

static unsigned __int128 plain_time(const placerule_machine *machine, const placerule_job *job, const placerule_machine *shared) {
    uint64_t size = machine->size.processor_milli == 0 ? 1u : machine->size.processor_milli;
    uint64_t used = machine->size.processor_milli == 0 ? 1u : plain_used(machine, job->claim.processor_milli);
    uint64_t shared_size = shared->size.processor_milli == 0 ? 1u : shared->size.processor_milli;
    uint64_t shared_speed = shared->speed_milli == 0 ? 1000u : shared->speed_milli;
    unsigned __int128 slowed = 2u * used > size ? 2u * used : size;
    return slowed * shared_size * shared_speed;
}

static bool not_later(const placerule_question *question, uint32_t chosen, uint32_t other) {
    const placerule_machine *best = &question->machines[chosen];
    const placerule_machine *machine = &question->machines[other];
    unsigned __int128 best_time = plain_time(best, &question->job, machine);
    unsigned __int128 time = plain_time(machine, &question->job, best);
    return best_time == time ? not_better(question, chosen, other) : best_time < time;
}

static bool placed_well(const placerule_question *question, uint32_t chosen, holds_against *holds) {
    if (chosen >= question->count || kit_plain_fits(&question->machines[chosen], &question->job) != PLACERULE_FITS) return false;
    for (uint32_t index = 0; index < question->count; index++) {
        bool fits = kit_plain_fits(&question->machines[index], &question->job) == PLACERULE_FITS;
        if (fits && !holds(question, chosen, index)) return false;
    }
    return true;
}

static bool refused_well(const placerule_question *question, placerule_reason given) {
    placerule_reason furthest = PLACERULE_NOT_OPEN;
    for (uint32_t index = 0; index < question->count; index++) {
        placerule_reason reason = kit_plain_fits(&question->machines[index], &question->job);
        if (reason == PLACERULE_FITS) return false;
        if (reason > furthest) furthest = reason;
    }
    return given == furthest;
}

static bool answer_holds(const placerule_question *question, placerule_answer answer, holds_against *holds) {
    if (answer.machine == PLACERULE_NO_MACHINE) return refused_well(question, answer.reason);
    return answer.reason == PLACERULE_FITS && placed_well(question, answer.machine, holds);
}

bool kit_answer_holds(const placerule_question *question, placerule_answer answer) {
    return answer_holds(question, answer, not_later);
}

bool kit_lowest_share_holds(const placerule_question *question, placerule_answer answer) {
    return answer_holds(question, answer, not_better);
}
