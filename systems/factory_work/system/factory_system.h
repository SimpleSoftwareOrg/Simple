#ifndef SYSTEMS_FACTORY_WORK_SYSTEM_FACTORY_SYSTEM_H
#define SYSTEMS_FACTORY_WORK_SYSTEM_FACTORY_SYSTEM_H

#include "lib/rt/evdecl/evdecl.h"

enum {
    FACTORY_SYSTEM_NUMBER = 1,
    FACTORY_TASK_SLOT = 1,
    FACTORY_RUN_SLOT = 3,
    FACTORY_INSTANCES = 4,
    FACTORY_SCREEN_INSTANCES = 2,
    FACTORY_RUN_INSTANCES = 16
};

extern const ev_system factory_system;

#endif
