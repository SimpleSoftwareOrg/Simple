#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/demand/demand.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void check_rate(uint32_t claimed, bool marked, uint64_t whole, uint64_t divisor) {
    if (marked) {
        require(claimed == 0);
        return;
    }
    require(divisor != 0);
    require(claimed == (whole / divisor > DEMAND_LARGEST ? DEMAND_LARGEST : whole / divisor));
}

static void check_marks(const demand *job, const demand_claim *claim) {
    bool no_time = job->run_ms == 0 || job->run_ms == DEMAND_UNKNOWN;
    bool no_disk = job->disk_operations == DEMAND_UNKNOWN || job->disk_kib == DEMAND_UNKNOWN;
    require(((claim->unknown & DEMAND_NO_PROCESSOR) != 0) == (no_time || job->processor_ms == DEMAND_UNKNOWN));
    require(((claim->unknown & DEMAND_NO_DISK) != 0) == (no_time || no_disk));
    require(((claim->unknown & DEMAND_NO_NETWORK) != 0) == (no_time || job->network_kib == DEMAND_UNKNOWN));
}

static void check_claim(const demand *job, const demand_claim *claim) {
    uint64_t run_ms = job->run_ms;
    uint64_t by_count = (uint64_t)job->disk_operations * 1000u / (run_ms == 0 ? 1u : run_ms);
    uint64_t by_size = (uint64_t)job->disk_kib * 1000u / (run_ms == 0 ? 1u : run_ms * 128u);
    require(claim->memory_kib == job->safe_memory_kib && claim->space_kib == job->safe_space_kib);
    check_marks(job, claim);
    check_rate(claim->processor_milli, (claim->unknown & DEMAND_NO_PROCESSOR) != 0, job->processor_ms * (uint64_t)2000, run_ms * 3);
    check_rate(claim->disk_operations_per_s, (claim->unknown & DEMAND_NO_DISK) != 0, by_count > by_size ? by_count : by_size, 1);
    check_rate(claim->network_kib_per_s, (claim->unknown & DEMAND_NO_NETWORK) != 0, job->network_kib * (uint64_t)1000, run_ms);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    demand_session session;
    demand_claim claim = {0};
    uint32_t burst_kib = 0;
    memset(&session, 0xff, sizeof session);
    memcpy(&session, data, size < sizeof session ? size : sizeof session);
    if (demand_claim_of(&session.rest, &claim)) check_claim(&session.rest, &claim);
    else require(session.rest.safe_memory_kib == DEMAND_UNKNOWN || session.rest.safe_space_kib == DEMAND_UNKNOWN);
    if (!demand_session_of(&session, &claim, &burst_kib)) return 0;
    require(session.safe_peak_kib != DEMAND_UNKNOWN);
    require(burst_kib == 0 ? session.safe_peak_kib <= claim.memory_kib : claim.memory_kib + burst_kib == session.safe_peak_kib);
    return 0;
}
