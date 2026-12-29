#include "systems/front/system/front_file.h"

enum { FRONT_LINKED = 0 };

#include "systems/front/system/front_rows.h"

const ev_system front_file_system = {
    .name = "front",
    .subsystems = front_subsystems,
    .subsystem_count = sizeof front_subsystems / sizeof front_subsystems[0],
    .foreign = &front_foreign,
    .shared = front_shared,
    .shared_count = FRONT_SHARED_INSTANCES,
    .inputs = front_inputs,
    .input_count = sizeof front_inputs / sizeof front_inputs[0],
    .outlets = front_outlets,
    .outlet_count = sizeof front_outlets / sizeof front_outlets[0],
    .step_bytes = FRONT_STEP_BYTES,
    .inbox_bytes = FRONT_INBOX_BYTES,
    .inbox_inputs = FRONT_INBOX_INPUTS,
};
