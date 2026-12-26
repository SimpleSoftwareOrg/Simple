#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/roomrule/roomrule.h"

typedef struct taken {
    uint64_t processor;
    uint64_t memory;
    uint64_t space;
    uint64_t disk;
    uint64_t network;
    uint32_t writers;
} taken;

static bool known(uint32_t figure) {
    return figure != DEMAND_UNKNOWN;
}

static bool claim_known(const demand_claim *claim) {
    bool hard = known(claim->memory_kib) && known(claim->space_kib);
    bool soft = known(claim->processor_milli) && known(claim->disk_operations_per_s) && known(claim->network_kib_per_s);
    return hard && soft && claim->unknown == 0;
}

static bool limits_known(const roomrule_limits *limits) {
    bool ceilings = known(limits->ceiling_memory_kib) && known(limits->ceiling_space_kib);
    bool reserves = known(limits->reserve_memory_kib) && known(limits->reserve_space_kib);
    return ceilings && reserves && known(limits->writers);
}

static bool job_known(const roomrule_job *job) {
    return claim_known(&job->booked) && (job->age_ms <= ROOMRULE_YOUNG_MS || claim_known(&job->used));
}

static bool all_known(const roomrule_machine *machine) {
    if (!claim_known(&machine->size) || !claim_known(&machine->others) || !limits_known(&machine->limits)) return false;
    if (!known(machine->memory_wait_milli) || !known(machine->disk_wait_milli)) return false;
    for (uint32_t index = 0; index < machine->count; index++) {
        if (!job_known(&machine->jobs[index])) return false;
    }
    return true;
}

static uint32_t larger_known(uint32_t booked, uint32_t used) {
    return known(used) && used > booked ? used : booked;
}

static taken taken_by_jobs(const roomrule_machine *machine) {
    taken sum = {0};
    for (uint32_t index = 0; index < machine->count; index++) {
        const roomrule_job *job = &machine->jobs[index];
        sum.processor += larger_known(job->booked.processor_milli, job->used.processor_milli);
        sum.memory += larger_known(job->booked.memory_kib, job->used.memory_kib);
        sum.space += larger_known(job->booked.space_kib, job->used.space_kib);
        sum.disk += larger_known(job->booked.disk_operations_per_s, job->used.disk_operations_per_s);
        sum.network += larger_known(job->booked.network_kib_per_s, job->used.network_kib_per_s);
        sum.writers += job->written_kib > ROOMRULE_HEAVY_KIB ? 1u : 0u;
    }
    return sum;
}

static uint32_t left(uint32_t whole, uint64_t used) {
    return used < whole ? (whole - used) & UINT32_MAX : 0;
}

static uint32_t left_below(uint32_t ceiling, uint32_t rest, uint64_t used) {
    return left(ceiling < rest ? ceiling : rest, used);
}

static demand_claim room_beside(const roomrule_machine *machine, const taken *ours) {
    const demand_claim *size = &machine->size;
    const demand_claim *others = &machine->others;
    const roomrule_limits *limits = &machine->limits;
    uint32_t memory = left(size->memory_kib, (uint64_t)others->memory_kib + limits->reserve_memory_kib);
    uint32_t space = left(size->space_kib, (uint64_t)others->space_kib + limits->reserve_space_kib);
    return (demand_claim){
        .processor_milli = left(size->processor_milli, others->processor_milli + ours->processor),
        .memory_kib = left_below(limits->ceiling_memory_kib, memory, ours->memory),
        .space_kib = left_below(limits->ceiling_space_kib, space, ours->space),
        .disk_operations_per_s = left(size->disk_operations_per_s, others->disk_operations_per_s + ours->disk),
        .network_kib_per_s = left(size->network_kib_per_s, others->network_kib_per_s + ours->network),
    };
}

static roomrule_reason first_closed(const demand_claim *room) {
    if (room->memory_kib == 0) return ROOMRULE_MEMORY;
    if (room->space_kib == 0) return ROOMRULE_SPACE;
    if (room->processor_milli == 0) return ROOMRULE_PROCESSOR;
    if (room->disk_operations_per_s == 0) return ROOMRULE_DISK;
    if (room->network_kib_per_s == 0) return ROOMRULE_NETWORK;
    return ROOMRULE_OPEN;
}

roomrule_answer roomrule_room(const roomrule_machine *machine) {
    roomrule_answer answer = {.closed = ROOMRULE_UNKNOWN, .only_small = true};
    taken ours;
    answer.brake = roomrule_brake_next(machine->brake, machine->disk_wait_milli, machine->now_ms);
    if (!all_known(machine)) return answer;
    ours = taken_by_jobs(machine);
    answer.room = room_beside(machine, &ours);
    answer.closed = first_closed(&answer.room);
    answer.only_small = machine->memory_wait_milli > ROOMRULE_MEMORY_HIGH_MILLI;
    answer.writers = answer.brake.closed ? 0 : left(machine->limits.writers, ours.writers);
    return answer;
}
