#ifndef SYSTEMS_TRADE_SYSTEM_TRADE_SYSTEM_H
#define SYSTEMS_TRADE_SYSTEM_TRADE_SYSTEM_H

#include "lib/rt/evdecl/evdecl.h"

enum {
    TRADE_SYSTEM_NUMBER = 5,
    TRADE_MIX_SLOT = 1,
    TRADE_MIX_INSTANCES = 7,
    TRADE_STEP_BYTES = 524288,
    TRADE_INBOX_BYTES = 4096,
    TRADE_INBOX_INPUTS = 1
};

extern const ev_system trade_system;

#endif
