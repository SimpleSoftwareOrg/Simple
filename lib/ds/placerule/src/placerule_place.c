#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/placerule/placerule.h"

enum { ROOMY_PARTS = 2, WORD_BITS = 32 };

typedef struct share {
    uint32_t used;
    uint32_t whole;
} share;

typedef struct product {
    uint64_t high;
    uint64_t low;
} product;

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

static share share_after(const placerule_machine *machine, const placerule_job *job) {
    uint32_t size = machine->size.processor_milli;
    if (size == 0) return (share){1, 1};
    return (share){machine->booked.processor_milli + at_most(job->claim.processor_milli, size), size};
}

static share slowing(share loaded) {
    return ROOMY_PARTS * (uint64_t)loaded.used <= loaded.whole ? (share){1, ROOMY_PARTS} : loaded;
}

static uint32_t speed_of(const placerule_machine *machine) {
    return machine->speed_milli == 0 ? PLACERULE_SPEED_MILLI : machine->speed_milli;
}

static product times(uint64_t left, uint32_t right) {
    uint64_t low = (left & UINT32_MAX) * right;
    return (product){(left >> WORD_BITS) * right + (low >> WORD_BITS), low & UINT32_MAX};
}

static int compare(uint64_t left, uint64_t right) {
    return (left > right) - (left < right);
}

static int compare_times(share left, uint32_t left_speed, share right, uint32_t right_speed) {
    product one = times((uint64_t)left.used * right.whole, right_speed);
    product other = times((uint64_t)right.used * left.whole, left_speed);
    return one.high != other.high ? compare(one.high, other.high) : compare(one.low, other.low);
}

static bool ends_sooner(const placerule_question *question, uint32_t left, uint32_t right) {
    const placerule_machine *one = &question->machines[left];
    const placerule_machine *other = &question->machines[right];
    share here = share_after(one, &question->job);
    share there = share_after(other, &question->job);
    int order = compare_times(slowing(here), speed_of(one), slowing(there), speed_of(other));
    return order != 0 ? order < 0 : (uint64_t)here.used * there.whole < (uint64_t)there.used * here.whole;
}

placerule_answer placerule_least_loaded(const placerule_question *question) {
    placerule_answer answer = {PLACERULE_NO_MACHINE, PLACERULE_NOT_OPEN};
    for (uint32_t index = 0; index < question->count; index++) {
        placerule_reason reason = placerule_fits(&question->machines[index], &question->job);
        if (reason == PLACERULE_FITS && (answer.machine == PLACERULE_NO_MACHINE || ends_sooner(question, index, answer.machine))) {
            answer.machine = index;
        }
        if (reason > answer.reason) answer.reason = reason;
    }
    if (answer.machine != PLACERULE_NO_MACHINE) answer.reason = PLACERULE_FITS;
    return answer;
}
