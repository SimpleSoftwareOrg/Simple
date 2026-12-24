#include "lib/ds/demand/demand.h"

enum { MS_PER_S = 1000, MILLI = 1000, SHARE_UP = 2, SHARE_DOWN = 3, KIB_PER_OPERATION = 128 };

static bool all_known(uint32_t left, uint32_t right) {
    return left != DEMAND_UNKNOWN && right != DEMAND_UNKNOWN;
}

static uint32_t divided(uint64_t amount, uint64_t divisor) {
    uint64_t result = amount / divisor;
    if (result > DEMAND_LARGEST) return DEMAND_LARGEST;
    return result & UINT32_MAX;
}

static bool put_processor(const demand *job, demand_claim *claim) {
    if (!all_known(job->processor_ms, job->run_ms) || job->run_ms == 0) return false;
    claim->processor_milli = divided((uint64_t)job->processor_ms * MILLI * SHARE_UP, (uint64_t)job->run_ms * SHARE_DOWN);
    return true;
}

static bool put_disk(const demand *job, demand_claim *claim) {
    uint64_t by_count = (uint64_t)job->disk_operations * KIB_PER_OPERATION;
    uint64_t by_size = job->disk_kib;
    uint64_t larger = by_count > by_size ? by_count : by_size;
    if (!all_known(job->disk_operations, job->disk_kib) || job->run_ms == DEMAND_UNKNOWN || job->run_ms == 0) return false;
    claim->disk_operations_per_s = divided(larger * MS_PER_S, (uint64_t)job->run_ms * KIB_PER_OPERATION);
    return true;
}

static bool put_network(const demand *job, demand_claim *claim) {
    if (!all_known(job->network_kib, job->run_ms) || job->run_ms == 0) return false;
    claim->network_kib_per_s = divided((uint64_t)job->network_kib * MS_PER_S, job->run_ms);
    return true;
}

bool demand_claim_of(const demand *job, demand_claim *claim) {
    if (!all_known(job->safe_memory_kib, job->safe_space_kib)) return false;
    *claim = (demand_claim){.memory_kib = job->safe_memory_kib, .space_kib = job->safe_space_kib};
    if (!put_processor(job, claim)) claim->unknown |= DEMAND_NO_PROCESSOR;
    if (!put_disk(job, claim)) claim->unknown |= DEMAND_NO_DISK;
    if (!put_network(job, claim)) claim->unknown |= DEMAND_NO_NETWORK;
    return true;
}

bool demand_session_of(const demand_session *session, demand_claim *rest, uint32_t *burst_kib) {
    uint32_t peak_kib = session->safe_peak_kib;
    if (peak_kib == DEMAND_UNKNOWN || !demand_claim_of(&session->rest, rest)) return false;
    *burst_kib = peak_kib > rest->memory_kib ? peak_kib - rest->memory_kib : 0;
    return true;
}
