#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/sim/placesim/tests/placesim_moving_kit.h"

enum { MACHINES = 3, JOBS = 12 };

typedef struct fuzz_job {
    uint16_t later_ms;
    uint16_t run_ms;
    uint16_t processor_ms;
    uint16_t space_kib;
    uint32_t disk_operations;
    uint32_t disk_kib;
    uint32_t network_kib;
    uint32_t set;
} fuzz_job;

typedef struct fuzz_input {
    placesim_pace paces[MACHINES];
    uint32_t set_kib[PLACESIM_MOVING_SETS];
    fuzz_job jobs[JOBS];
} fuzz_input;

static fuzz_input g_input;
static placesim_result g_first;
static placesim_result g_second;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void add_jobs(bool with_sets) {
    uint64_t asked_ms = 0;
    for (uint32_t index = 0; index < JOBS; index++) {
        const fuzz_job *job = &g_input.jobs[index];
        demand *truth;
        asked_ms += job->later_ms;
        truth = placesim_moving_job(asked_ms, with_sets ? job->set % (PLACESIM_MOVING_SETS + 1) : 0, 1);
        truth->run_ms = job->run_ms;
        truth->processor_ms = job->processor_ms;
        truth->space_kib = job->space_kib;
        truth->disk_operations = job->disk_operations;
        truth->disk_kib = job->disk_kib;
        truth->network_kib = job->network_kib;
    }
}

static void lay(bool with_limits) {
    static const placesim_pace unlimited = {0, 0, 0, 0};
    (void)placesim_moving_begin();
    for (uint32_t set = 0; set < PLACESIM_MOVING_SETS; set++) placesim_moving_set(g_input.set_kib[set]);
    for (uint32_t index = 0; index < MACHINES; index++) {
        placesim_moving_machine(with_limits ? g_input.paces[index] : unlimited)->size.space_kib = UINT16_MAX;
    }
    add_jobs(with_limits);
}

static void nothing_changes_without_figures(void) {
    lay(false);
    require(placesim_moving_run(&g_first) == PLACESIM_OK);
    placesim_kit_plan()->moving = NULL;
    require(placesim_moving_run(&g_second) == PLACESIM_OK);
    require(memcmp(&g_first, &g_second, sizeof g_first) == 0);
}

static void every_job_ends(void) {
    lay(true);
    if (placesim_moving_run(&g_first) != PLACESIM_OK) return;
    require(g_first.ended == JOBS && g_first.left_waiting == 0 && g_first.booked_above_size == 0);
    for (uint32_t job = 0; job < JOBS; job++) require(placesim_kit_heard()->ends[job] == 1);
    require(!placesim_kit_heard()->early);
    require(placesim_moving_run(&g_second) == PLACESIM_OK);
    require(memcmp(&g_first, &g_second, sizeof g_first) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&g_input, 0, sizeof g_input);
    if (size != 0) memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    nothing_changes_without_figures();
    every_job_ends();
    return 0;
}
