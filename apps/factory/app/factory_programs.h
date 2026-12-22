#ifndef APPS_FACTORY_APP_FACTORY_PROGRAMS_H
#define APPS_FACTORY_APP_FACTORY_PROGRAMS_H

#include <stdbool.h>

#include "lib/drv/proc/proc.h"
#include "apps/factory/container/container.h"
#include "systems/factory_work/run/run_keep/run_keep.h"

enum { FACTORY_PROGRAMS = 2, FACTORY_PROGRAM_RUN = 0, FACTORY_PROGRAM_KILL = 1 };

enum { FACTORY_RUN_LIMIT = RUN_KEEP_ACTIVE_MAX + RUN_KEEP_HELPERS_MAX };

_Static_assert(FACTORY_RUN_LIMIT > RUN_KEEP_ACTIVE_MAX, "the driver has a child slot for a stop helper");
_Static_assert(FACTORY_RUN_LIMIT <= PROCD_RUNS_MAX, "the driver can hold every run the factory keeps");

typedef struct factory_programs {
    container_list lists[FACTORY_PROGRAMS];
    procd_template templates[FACTORY_PROGRAMS][PROCD_TEMPLATES_MAX];
    procd_program rows[FACTORY_PROGRAMS];
} factory_programs;

bool factory_programs_build(factory_programs *programs, const container_spec *spec);

#endif
