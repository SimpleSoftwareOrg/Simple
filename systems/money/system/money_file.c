#include "systems/money/system/money_file.h"

enum { MONEY_LINKED = 0 };

#include "systems/money/system/money_rows.h"

const ev_system money_file_system = {
    .name = "money",
    .subsystems = money_subsystems,
    .subsystem_count = sizeof money_subsystems / sizeof money_subsystems[0],
    .foreign = &money_foreign,
    .shared = money_shared,
    .shared_count = MONEY_SHARED_INSTANCES,
    .inputs = money_inputs,
    .input_count = MONEY_INPUT_COUNT,
    .outlets = money_outlets,
    .outlet_count = sizeof money_outlets / sizeof money_outlets[0],
    .step_bytes = MONEY_STEP_BYTES,
    .inbox_bytes = MONEY_INBOX_BYTES,
    .inbox_inputs = MONEY_INBOX_INPUTS,
};
