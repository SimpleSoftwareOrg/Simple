#ifndef LIB_DS_ROOMRULE_ROOMRULE_H
#define LIB_DS_ROOMRULE_ROOMRULE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/demand/demand.h"

enum {
    ROOMRULE_YOUNG_MS = 10000,
    ROOMRULE_DISK_HIGH_MILLI = 200,
    ROOMRULE_DISK_LOW_MILLI = 100,
    ROOMRULE_DISK_LOW_MS = 30000,
    ROOMRULE_MEMORY_HIGH_MILLI = 100,
    ROOMRULE_SMALL_KIB = 262144,
    ROOMRULE_HEAVY_KIB = 1048576,
    ROOMRULE_WRITERS = 2
};

typedef struct roomrule_job {
    demand_claim booked;
    demand_claim used;
    uint32_t written_kib;
    uint32_t age_ms;
} roomrule_job;

typedef struct roomrule_limits {
    uint32_t ceiling_memory_kib;
    uint32_t ceiling_space_kib;
    uint32_t reserve_memory_kib;
    uint32_t reserve_space_kib;
    uint32_t writers;
} roomrule_limits;

typedef struct roomrule_brake {
    uint64_t low_since_ms;
    bool low;
    bool closed;
} roomrule_brake;

typedef struct roomrule_machine {
    demand_claim size;
    demand_claim others;
    roomrule_limits limits;
    uint32_t memory_wait_milli;
    uint32_t disk_wait_milli;
    uint64_t now_ms;
    roomrule_brake brake;
    const roomrule_job *jobs;
    uint32_t count;
} roomrule_machine;

typedef enum {
    ROOMRULE_OPEN = 0,
    ROOMRULE_UNKNOWN,
    ROOMRULE_MEMORY,
    ROOMRULE_SPACE,
    ROOMRULE_PROCESSOR,
    ROOMRULE_DISK,
    ROOMRULE_NETWORK,
    ROOMRULE_MEMORY_PRESSURE,
    ROOMRULE_DISK_PRESSURE,
    ROOMRULE_WRITERS_FULL
} roomrule_reason;

typedef struct roomrule_answer {
    demand_claim room;
    roomrule_reason closed;
    uint32_t writers;
    bool only_small;
    roomrule_brake brake;
} roomrule_answer;

typedef struct roomrule_start {
    uint32_t memory_kib;
    uint32_t written_kib;
} roomrule_start;

__attribute__((warn_unused_result)) roomrule_brake roomrule_brake_next(roomrule_brake brake, uint32_t disk_wait_milli, uint64_t now_ms);
__attribute__((warn_unused_result)) roomrule_answer roomrule_room(const roomrule_machine *machine);
__attribute__((warn_unused_result)) roomrule_reason roomrule_lets(const roomrule_answer *answer, const roomrule_start *start);

#endif
