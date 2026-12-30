#ifndef TOOLS_CREW_EXAMPLES_03_LAMPBOOK_H
#define TOOLS_CREW_EXAMPLES_03_LAMPBOOK_H

#include "lib/rt/evdecl/evdecl.h"
#include "tools/crew/examples/02/lamp_catalog.h"

typedef struct lampbook_state {
    lamp_lights lights;
} lampbook_state;

extern const ev_module lampbook_module;

#endif
