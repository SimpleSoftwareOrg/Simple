#ifndef SYSTEMS_TRADE_MIX_MIX_STATUS_MIX_STATUS_H
#define SYSTEMS_TRADE_MIX_MIX_STATUS_MIX_STATUS_H

#include "lib/rt/evdecl/evdecl.h"

enum { MIX_STATUS_SHAPE_LINE = 1, MIX_STATUS_KEY_COUNT = 1, MIX_STATUS_KEY_DAY = 2, MIX_STATUS_KEY_TOTAL = 3 };

extern const ev_module mix_status_module;

#endif
