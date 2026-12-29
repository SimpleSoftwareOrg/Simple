#ifndef LIB_MOD_ACTS_ACTS_H
#define LIB_MOD_ACTS_ACTS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/mod/acts/catalog/acts_catalog.h"
#include "lib/mod/acts/catalog/acts_rules.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"

typedef struct acts_clock {
    uint32_t wake_s;
    uint32_t reserved;
} acts_clock;

typedef struct acts_state {
    acts_waiting waiting;
    acts_clock clock;
} acts_state;

_Static_assert(offsetof(acts_state, clock) == sizeof(acts_waiting), "the clock follows the open acts");
_Static_assert(sizeof(acts_state) == sizeof(acts_waiting) + 8, "the state is its two parts");

extern const ev_module acts_module;
extern const clockwake_probe acts_clock_probe;

__attribute__((warn_unused_result)) clockwake_need acts_need(const acts_waiting *waiting, int64_t time_us);
__attribute__((warn_unused_result)) clockwake_need acts_need_view(const ev_view *view, int64_t time_us);

#endif
