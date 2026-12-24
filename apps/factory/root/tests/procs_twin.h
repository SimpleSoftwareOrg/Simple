#ifndef APPS_FACTORY_ROOT_TESTS_PROCS_TWIN_H
#define APPS_FACTORY_ROOT_TESTS_PROCS_TWIN_H

#include <stdbool.h>

#include "apps/factory/root/factory_program.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simproc/simproc.h"

enum { PROCS_TWIN_DIR = 3, PROCS_TWIN_SEED = 7 };

bool procs_twin_use(simproc *world, simclock_t *clock);
bool procs_twin_use_program(simproc *world, simclock_t *clock, const factory_program_sys *sys, void *ctx);
bool procs_twin_use_table(simproc *world, simclock_t *clock, const pproc_sys_t *table);
bool procs_twin_use_disk(simproc *world, simclock_t *clock);

#endif
