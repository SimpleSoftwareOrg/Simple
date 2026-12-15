#ifndef SYSTEMS_HOUSE_SYSTEM_HOUSE_SYSTEM_H
#define SYSTEMS_HOUSE_SYSTEM_HOUSE_SYSTEM_H

#include "lib/rt/evdecl/evdecl.h"

enum {
    HOUSE_SYSTEM_NUMBER = 6,
    HOUSE_KNOWHOW_SLOT = 1,
    HOUSE_KNOWHOW_INSTANCES = 6,
    HOUSE_SHARED_INSTANCES = 1,
    HOUSE_STEP_BYTES = 524288,
    HOUSE_INBOX_BYTES = 4096,
    HOUSE_INBOX_INPUTS = 1
};

extern const ev_system house_system;

#endif
