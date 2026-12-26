#include "lib/sim/placesim/tests/placesim_moving_kit.h"

#include <string.h>

static placesim g_moving_sim;
static placesim_moving g_moving;
static placesim_pace g_paces[PLACESIM_MACHINES];
static placesim_input g_inputs[KIT_JOBS];
static uint32_t g_set_kib[PLACESIM_MOVING_SETS];

placesim_moving *placesim_moving_begin(void) {
    memset(g_paces, 0, sizeof g_paces);
    memset(g_inputs, 0, sizeof g_inputs);
    memset(g_set_kib, 0, sizeof g_set_kib);
    g_moving = (placesim_moving){.paces = g_paces, .inputs = g_inputs, .set_kib = g_set_kib};
    placesim_kit_begin()->moving = &g_moving;
    return &g_moving;
}

placesim_machine *placesim_moving_machine(placesim_pace pace) {
    placesim_machine *machine;
    g_paces[placesim_kit_plan()->machine_count] = pace;
    machine = placesim_kit_machine(9000, 1000);
    machine->size.space_kib = PLACESIM_MOVING_SPACE;
    machine->size.disk_operations_per_s = PLACESIM_MOVING_WIDE;
    machine->size.network_kib_per_s = PLACESIM_MOVING_WIDE;
    return machine;
}

void placesim_moving_set(uint32_t set_kib) {
    g_set_kib[g_moving.set_count] = set_kib;
    g_moving.set_count++;
}

demand *placesim_moving_job(uint64_t asked_ms, uint32_t set, uint32_t written_kib) {
    g_inputs[placesim_kit_plan()->job_count] = (placesim_input){.set = set, .written_kib = written_kib};
    return &placesim_kit_job(asked_ms, 1000, 0)->truth;
}

void placesim_moving_reader(uint64_t asked_ms, uint32_t disk_kib) {
    placesim_moving_job(asked_ms, 0, 0)->disk_kib = disk_kib;
}

placesim_rc placesim_moving_run(placesim_result *result) {
    return placesim_run(&g_moving_sim, placesim_kit_plan(), result);
}

const placesim_loads *placesim_moving_loads(void) {
    return &g_moving_sim.loads;
}
