#include "systems/posting/system/posting_system.h"

enum { POSTING_LINKED = 1 };

#include "systems/posting/system/posting_rows.h"

const declare_table posting_editorial_tools_table = {
    .tools = posting_system_ed_tools, .tool_count = POSTING_EDITORIAL_TOOLS};

const declare_table posting_channels_tools_table = {
    .tools = chan_setup_tool_rows, .tool_count = POSTING_CHANNELS_TOOLS};

const declare_table posting_assist_tools_table = {
    .tools = posting_system_as_tools, .tool_count = POSTING_ASSIST_TOOLS};

const ev_system posting_system = {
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
