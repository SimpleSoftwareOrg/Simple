#include "systems/house/system/house_file.h"

enum { HOUSE_LINKED = 0 };

#include "systems/house/system/house_rows.h"

const ev_system house_file_system = {
    .name = "house",
    .subsystems = house_subsystems,
    .subsystem_count = sizeof house_subsystems / sizeof house_subsystems[0],
    .foreign = &house_foreign,
    .shared = house_shared,
    .shared_count = HOUSE_SHARED_INSTANCES,
    .inputs = house_inputs,
    .input_count = sizeof house_inputs / sizeof house_inputs[0],
    .outlets = house_outlets,
    .outlet_count = sizeof house_outlets / sizeof house_outlets[0],
    .step_bytes = HOUSE_STEP_BYTES,
    .inbox_bytes = HOUSE_INBOX_BYTES,
    .inbox_inputs = HOUSE_INBOX_INPUTS,
};
