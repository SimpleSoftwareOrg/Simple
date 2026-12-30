#ifndef TOOLS_CREW_EXAMPLES_05_LAMPWATCH_H
#define TOOLS_CREW_EXAMPLES_05_LAMPWATCH_H

#include "lib/rt/evdecl/evdecl.h"

enum { LAMPWATCH_AFTER_S = 600 };

typedef struct lampwatch_wait {
    uint32_t end_s;
    uint32_t wake_s;
} lampwatch_wait;

extern const ev_module lampwatch_module;

#endif
