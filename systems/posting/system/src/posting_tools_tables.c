#include "systems/posting/channels/chan_setup/chan_setup.h"
#include "systems/posting/system/posting_system.h"
#include "systems/posting/system/src/posting_system_tables.h"

const declare_table posting_editorial_tools_table = {
    .tools = posting_system_ed_tools, .tool_count = POSTING_EDITORIAL_TOOLS};

const declare_table posting_channels_tools_table = {
    .tools = chan_setup_tool_rows, .tool_count = POSTING_CHANNELS_TOOLS};

const declare_table posting_assist_tools_table = {
    .tools = posting_system_as_tools, .tool_count = POSTING_ASSIST_TOOLS};
