#ifndef APPS_FACTORY_ROOT_TESTS_PROCS_TWIN_H
#define APPS_FACTORY_ROOT_TESTS_PROCS_TWIN_H

#include <stdbool.h>

#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simproc/simproc.h"

enum { PROCS_TWIN_DIR = 3, PROCS_TWIN_SEED = 7 };

bool procs_twin_use(simproc *world, simclock_t *clock);

#endif
