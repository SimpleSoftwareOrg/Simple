#ifndef LIB_DS_DEMAND_DEMAND_H
#define LIB_DS_DEMAND_DEMAND_H

#include <stdbool.h>
#include <stdint.h>

static const uint32_t DEMAND_UNKNOWN = UINT32_MAX;
static const uint32_t DEMAND_LARGEST = UINT32_MAX - 1u;

typedef struct demand {
    uint32_t run_ms;
    uint32_t processor_ms;
    uint32_t memory_kib;
    uint32_t space_kib;
    uint32_t disk_operations;
    uint32_t disk_kib;
    uint32_t network_kib;
    uint32_t safe_memory_kib;
    uint32_t safe_space_kib;
} demand;

_Static_assert(sizeof(demand) == 36, "a demand is 36 bytes");

enum { DEMAND_NO_PROCESSOR = 1, DEMAND_NO_DISK = 2, DEMAND_NO_NETWORK = 4 };

typedef struct demand_claim {
    uint32_t processor_milli;
    uint32_t memory_kib;
    uint32_t space_kib;
    uint32_t disk_operations_per_s;
    uint32_t network_kib_per_s;
    uint32_t unknown;
} demand_claim;

typedef struct demand_session {
    demand rest;
    uint32_t safe_peak_kib;
} demand_session;

__attribute__((warn_unused_result)) bool demand_claim_of(const demand *job, demand_claim *claim);
__attribute__((warn_unused_result)) bool demand_session_of(const demand_session *session, demand_claim *rest, uint32_t *burst_kib);

#endif
