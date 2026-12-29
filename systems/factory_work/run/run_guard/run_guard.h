#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_GUARD_RUN_GUARD_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_GUARD_RUN_GUARD_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/patch/patch.h"

enum {
    RUN_GUARD_SLOTS = 4,
    RUN_GUARD_WALL_MS = 60000,
    RUN_GUARD_LIST_MAX = 65536,
    RUN_GUARD_STREAMS = 3
};

typedef struct run_guard_slot {
    uint64_t run_id;
    uint32_t rows_bytes;
    uint32_t files;
    uint32_t list_bytes;
    uint32_t reserved;
    uint8_t list[RUN_GUARD_HASH_BYTES];
    char rows[PATCH_ROWS_BYTES];
} run_guard_slot;

typedef struct run_guard_table {
    uint64_t next;
    run_guard_slot slots[RUN_GUARD_SLOTS];
} run_guard_table;

typedef struct run_guard_state {
    run_guard_table table;
} run_guard_state;

enum { RUN_GUARD_SCRATCH_BYTES = sizeof(patch_guard_room) };

_Static_assert(sizeof(run_guard_slot) == 8248, "a slot is 8,248 bytes");
_Static_assert(sizeof(run_guard_table) == 33000, "the table is 33,000 bytes");

__attribute__((warn_unused_result)) const run_guard_slot *run_guard_find(const run_guard_table *table, uint64_t run_id);

extern const ev_module run_guard_module;

#endif
