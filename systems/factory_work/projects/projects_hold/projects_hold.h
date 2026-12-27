#ifndef SYSTEMS_FACTORY_WORK_PROJECTS_PROJECTS_HOLD_PROJECTS_HOLD_H
#define SYSTEMS_FACTORY_WORK_PROJECTS_PROJECTS_HOLD_PROJECTS_HOLD_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { PROJECTS_HOLD_ARENA_BYTES = 16384, PROJECTS_HOLD_TEXT_BYTES = 16384, PROJECTS_HOLD_SCRATCH_BYTES = 32768 };

typedef struct projects_hold_scratch {
    _Alignas(16) unsigned char arena[PROJECTS_HOLD_ARENA_BYTES];
    char text[PROJECTS_HOLD_TEXT_BYTES];
} projects_hold_scratch;

_Static_assert(sizeof(projects_hold_scratch) == PROJECTS_HOLD_SCRATCH_BYTES, "the scratch is 32,768 bytes");

extern const ev_module projects_hold_module;

#endif
