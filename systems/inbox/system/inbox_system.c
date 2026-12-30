#include "systems/inbox/system/inbox_system.h"

enum { INBOX_LINKED = 1 };

#include "systems/inbox/system/inbox_rows.h"

const ev_system inbox_system = {
    .name = "inbox",
    .subsystems = inbox_subsystems,
    .subsystem_count = sizeof inbox_subsystems / sizeof inbox_subsystems[0],
    .foreign = &inbox_foreign,
    .shared = NULL,
    .shared_count = 0,
    .inputs = inbox_inputs,
    .input_count = INBOX_INPUT_COUNT,
    .outlets = inbox_outlets,
    .outlet_count = INBOX_OUTLET_COUNT,
    .step_bytes = INBOX_STEP_BYTES,
    .inbox_bytes = INBOX_INBOX_BYTES,
    .inbox_inputs = INBOX_INBOX_INPUTS,
};
