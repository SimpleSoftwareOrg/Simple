#ifndef SYSTEMS_DESK_SYSTEM_DESK_SYSTEM_H
#define SYSTEMS_DESK_SYSTEM_DESK_SYSTEM_H

#include "lib/rt/evdecl/evdecl.h"

enum {
    DESK_SYSTEM_NUMBER = 8,
    DESK_GUEST_SLOT = 1,
    DESK_GUEST_INSTANCES = 4,
    DESK_WORK_SLOT = 2,
    DESK_WORK_INSTANCES = 4,
    DESK_INPUT_COUNT = 37,
    DESK_OUTLET_COUNT = 31,
    DESK_STEP_BYTES = 32768,
    DESK_INBOX_BYTES = 32768,
    DESK_INBOX_INPUTS = 4
};

extern const ev_system desk_system;

#endif
