#include "tools/lake/placereplay/tests/read_kit.h"

static placereplay_jobs g_jobs;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void check_row(const placereplay_job *row, uint64_t before_ms) {
    kit_require(row->asked_ms >= before_ms && row->asked_ms <= PLACEREPLAY_LATEST_MS);
    kit_require(row->job_class < 2 && row->machine < 2 && row->end < PLACEREPLAY_ENDS);
    kit_require(row->used.safe_memory_kib == DEMAND_UNKNOWN && row->used.safe_space_kib == DEMAND_UNKNOWN);
    if (row->end == PLACEREPLAY_WALL) kit_require(row->used.run_ms == DEMAND_UNKNOWN);
    if (row->end == PLACEREPLAY_MEMORY) kit_require(row->used.memory_kib == DEMAND_UNKNOWN);
    if (row->end == PLACEREPLAY_DISK) kit_require(row->used.space_kib == DEMAND_UNKNOWN);
}

static void check(const placereplay_jobs *jobs) {
    uint64_t before_ms = 0;
    uint32_t known = 0;
    kit_require(jobs->count <= PLACEREPLAY_JOBS);
    for (uint32_t index = 0; index < jobs->count; index++) {
        check_row(&jobs->rows[index], before_ms);
        before_ms = jobs->rows[index].asked_ms;
        known += jobs->rows[index].used.network_kib != DEMAND_UNKNOWN ? 1u : 0u;
    }
    kit_require(jobs->known[COSTBOOK_NETWORK] == known);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (kit_jobs_of((core_str_t){(const char *)data, size}, &g_jobs) == 0) check(&g_jobs);
    if (kit_jobs_of(kit_fuzz_text(KIT_JOBS, data, size), &g_jobs) == 0) check(&g_jobs);
    return 0;
}
