#ifndef SYSTEMS_FLEET_SYSTEM_FLEET_SYSTEM_H
#define SYSTEMS_FLEET_SYSTEM_FLEET_SYSTEM_H

#include "lib/rt/evdecl/evdecl.h"

enum {
    FLEET_CLUSTER = 1,
    FLEET_STEP_BYTES = 65536,
    FLEET_INBOX_BYTES = 131072,
    FLEET_INBOX_INPUTS = 64
};

extern const ev_system fleet_system;

#endif
