#include "systems/posting/system/posting_file.h"

enum { POSTING_LINKED = 0 };

#include "systems/posting/system/posting_rows.h"

const ev_system posting_file_system = {
    .name = "posting",
    .subsystems = posting_subsystems,
    .subsystem_count = 3,
    .foreign = &posting_foreign,
    .shared = posting_shared,
    .shared_count = POSTING_SHARED_INSTANCES,
    .inputs = posting_inputs,
    .input_count = sizeof posting_inputs / sizeof posting_inputs[0],
    .outlets = posting_outlets,
    .outlet_count = sizeof posting_outlets / sizeof posting_outlets[0],
    .step_bytes = POSTING_STEP_BYTES,
    .inbox_bytes = POSTING_INBOX_BYTES,
    .inbox_inputs = POSTING_INBOX_INPUTS,
};
