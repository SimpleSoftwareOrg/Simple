#include "systems/trade/system/trade_file.h"

enum { TRADE_LINKED = 0 };

#include "systems/trade/system/trade_rows.h"

const ev_system trade_file_system = {
    .name = "trade",
    .subsystems = trade_subsystems,
    .subsystem_count = sizeof trade_subsystems / sizeof trade_subsystems[0],
    .foreign = &trade_foreign,
    .inputs = trade_inputs,
    .input_count = sizeof trade_inputs / sizeof trade_inputs[0],
    .outlets = trade_outlets,
    .outlet_count = sizeof trade_outlets / sizeof trade_outlets[0],
    .step_bytes = TRADE_STEP_BYTES,
    .inbox_bytes = TRADE_INBOX_BYTES,
    .inbox_inputs = TRADE_INBOX_INPUTS,
};
