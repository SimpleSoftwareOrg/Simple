#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_PULL_RUN_PULL_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_PULL_RUN_PULL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/pull/pull.h"

enum { RUN_PULL_SLOTS = 8, RUN_PULL_SLOT_BYTES = 48, RUN_PULL_TABLE_BYTES = 400, RUN_PULL_LIFE_S = 86400 };

typedef struct run_pull_slot {
    uint64_t run_id;
    uint64_t step_run;
    uint32_t pull;
    uint32_t left_s;
    uint32_t life_s;
    uint8_t used;
    uint8_t asking;
    uint8_t misses;
    uint8_t has;
    pull_state seen;
    uint8_t fresh_left;
    uint8_t fresh_life;
    uint8_t unsure;
    uint8_t reserved[1];
} run_pull_slot;

typedef struct run_pull_table {
    uint32_t wake_s;
    uint32_t evicted;
    uint64_t claims;
    run_pull_slot slots[RUN_PULL_SLOTS];
} run_pull_table;

_Static_assert(sizeof(run_pull_slot) == RUN_PULL_SLOT_BYTES, "a pull slot is 48 bytes");
_Static_assert(sizeof(run_pull_table) == RUN_PULL_TABLE_BYTES, "the pull table is 400 bytes");
_Static_assert(offsetof(run_pull_table, slots) == 16, "the pull slots start at 16");

typedef struct run_pull_state {
    run_pull_table table;
} run_pull_state;

_Static_assert(sizeof(run_pull_state) == RUN_PULL_TABLE_BYTES, "the pull state is one table");

extern const ev_module run_pull_module;
extern const clockwake_probe run_pull_clock_probe;

__attribute__((warn_unused_result)) bool run_pull_waiting(const run_pull_slot *slot);
__attribute__((warn_unused_result)) clockwake_need run_pull_need(const run_pull_table *table);

#endif
