#include "systems/venue/system/venue_file.h"

enum { VENUE_LINKED = 0 };

#include "systems/venue/system/venue_rows.h"

const ev_system venue_file_system = {
    .name = "venue",
    .subsystems = venue_subsystems,
    .subsystem_count = sizeof venue_subsystems / sizeof venue_subsystems[0],
    .foreign = &venue_foreign,
    .shared = venue_shared,
    .shared_count = VENUE_SHARED_INSTANCES,
    .inputs = venue_inputs,
    .input_count = sizeof venue_inputs / sizeof venue_inputs[0],
    .outlets = venue_outlets,
    .outlet_count = sizeof venue_outlets / sizeof venue_outlets[0],
    .step_bytes = VENUE_STEP_BYTES,
    .inbox_bytes = VENUE_INBOX_BYTES,
    .inbox_inputs = VENUE_INBOX_INPUTS,
};
