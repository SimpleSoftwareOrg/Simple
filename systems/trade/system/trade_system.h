#ifndef SYSTEMS_TRADE_SYSTEM_TRADE_SYSTEM_H
#define SYSTEMS_TRADE_SYSTEM_TRADE_SYSTEM_H

#include "lib/rt/evdecl/evdecl.h"

enum {
    TRADE_SYSTEM_NUMBER = 5,
    TRADE_MIX_SLOT = 1,
    TRADE_MIX_INSTANCES = 7,
    TRADE_RECIPES_SLOT = 2,
    TRADE_RECIPES_INSTANCES = 4,
    TRADE_STEP_BYTES = 532480,
    TRADE_INBOX_BYTES = 4096,
    TRADE_INBOX_INPUTS = 2
};

extern const ev_system trade_system;

#endif
