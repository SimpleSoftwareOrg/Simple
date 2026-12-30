#include "systems/outside/system/outside_system.h"

enum { OUTSIDE_LINKED = 1 };

#include "systems/outside/system/outside_rows.h"

const ev_system outside_system = {
    .name = "outside",
    .subsystems = outside_subsystems,
    .subsystem_count = sizeof outside_subsystems / sizeof outside_subsystems[0],
    .foreign = &outside_foreign,
    .shared = outside_shared,
    .shared_count = OUTSIDE_SHARED_INSTANCES,
    .inputs = outside_inputs,
    .input_count = OUTSIDE_INPUT_COUNT,
    .outlets = outside_outlets,
    .outlet_count = OUTSIDE_OUTLET_COUNT,
    .step_bytes = OUTSIDE_STEP_BYTES,
    .inbox_bytes = OUTSIDE_INBOX_BYTES,
    .inbox_inputs = OUTSIDE_INBOX_INPUTS,
};
