#ifndef SYSTEMS_POSTING_SYSTEM_POSTING_SYSTEM_H
#define SYSTEMS_POSTING_SYSTEM_POSTING_SYSTEM_H

#include "lib/rt/evdecl/evdecl.h"
#include "lib/view/declare/declare.h"

enum {
    POSTING_SYSTEM_NUMBER = 7,
    POSTING_EDITORIAL_SLOT = 1,
    POSTING_CHANNELS_SLOT = 2,
    POSTING_ASSIST_SLOT = 4,
    POSTING_EDITORIAL_INSTANCES = 15,
    POSTING_CHANNELS_INSTANCES = 13,
    POSTING_ASSIST_INSTANCES = 7,
    POSTING_SHARED_INSTANCES = 1,
    POSTING_EDITORIAL_TOOLS = 22,
    POSTING_CHANNELS_TOOLS = 4,
    POSTING_ASSIST_TOOLS = 13,
    POSTING_STEP_BYTES = 4194304,
    POSTING_INBOX_BYTES = 65536,
    POSTING_INBOX_INPUTS = 8
};

extern const ev_system posting_system;
extern const declare_table posting_editorial_tools_table;
extern const declare_table posting_channels_tools_table;
extern const declare_table posting_assist_tools_table;

#endif
