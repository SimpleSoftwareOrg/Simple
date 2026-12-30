#include "systems/screens/system/screens_file.h"

enum { SCREENS_LINKED = 0 };

#include "systems/screens/system/screens_rows.h"

const ev_system screens_file_system = {
    .name = "screens",
    .subsystems = screens_subsystems,
    .subsystem_count = sizeof screens_subsystems / sizeof screens_subsystems[0],
    .foreign = &screens_foreign,
    .shared = screens_shared,
    .shared_count = SCREENS_SHARED_INSTANCES,
    .inputs = screens_inputs,
    .input_count = sizeof screens_inputs / sizeof screens_inputs[0],
    .outlets = screens_outlets,
    .outlet_count = sizeof screens_outlets / sizeof screens_outlets[0],
    .step_bytes = SCREENS_STEP_BYTES,
    .inbox_bytes = SCREENS_INBOX_BYTES,
    .inbox_inputs = SCREENS_INBOX_INPUTS,
};
