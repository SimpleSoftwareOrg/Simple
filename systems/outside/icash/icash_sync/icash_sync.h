#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_ICASH_SYNC_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_SYNC_ICASH_SYNC_H

#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/outside/icash/icash_sync_next/icash_sync_next.h"

enum { ICASH_SYNC_SCRATCH_BYTES = 21480 };

typedef struct icash_sync_state {
    icash_sync_sync sync;
} icash_sync_state;

_Static_assert(sizeof(icash_sync_state) == 21416, "the module state is the selector");

extern const ev_module icash_sync_module;

__attribute__((warn_unused_result)) clockwake_need icash_sync_need_view(const ev_view *view, int64_t time_us);

extern const clockwake_probe icash_sync_clock_probe;

#endif
