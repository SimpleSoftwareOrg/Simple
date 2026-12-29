#ifndef SYSTEMS_DESK_SYSTEM_DESK_SYSTEM_H
#define SYSTEMS_DESK_SYSTEM_DESK_SYSTEM_H

#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    DESK_SYSTEM_NUMBER = 8,
    DESK_GUEST_SLOT = 1,
    DESK_GUEST_INSTANCES = 4,
    DESK_WORK_SLOT = 2,
    DESK_WORK_INSTANCES = 10,
    DESK_INPUT_COUNT = 77,
    DESK_OUTLET_COUNT = 70,
    DESK_STEP_BYTES = 4194304,
    DESK_INBOX_BYTES = 131072,
    DESK_INBOX_INPUTS = 4
};

typedef struct desk_system_binding {
    outcall_state outcall_initial;
    ev_instance work_instances[DESK_WORK_INSTANCES];
    ev_subsystem subsystems[2];
    ev_system system;
} desk_system_binding;

__attribute__((warn_unused_result)) bool desk_system_bind(desk_system_binding *binding, uint16_t system_number);

extern const ev_system desk_system;

#endif
