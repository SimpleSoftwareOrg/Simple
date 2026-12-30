#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SAID_RUN_SAID_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SAID_RUN_SAID_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "lib/fmt/said/said.h"

enum { RUN_SAID_SLOTS = RUN_KEEP_ACTIVE_MAX + 2, RUN_SAID_WALL_MS = 60000 };

enum { RUN_SAID_SLOT_FREE = 0, RUN_SAID_SLOT_RUNNING = 1, RUN_SAID_SLOT_STORING = 2, RUN_SAID_SLOT_READING = 3 };

typedef struct run_said_slot {
    uint64_t run_id;
    uint32_t chunks;
    uint8_t state;
    uint8_t broken;
    uint8_t pad[2];
    uint8_t hashes[SAID_CHUNKS_MAX][SAID_HASH_BYTES];
} run_said_slot;

_Static_assert(sizeof(run_said_slot) == 7696, "a slot is 7,696 bytes");

typedef struct run_said_table {
    run_said_slot slots[RUN_SAID_SLOTS];
} run_said_table;

typedef struct run_said_state {
    run_said_table table;
} run_said_state;

extern const ev_module run_said_module;

__attribute__((warn_unused_result)) uint32_t run_said_find(const run_said_table *table, uint64_t run_id);
__attribute__((warn_unused_result)) uint32_t run_said_index(const run_said_table *table, uint64_t run_id, uint8_t state);
__attribute__((warn_unused_result)) uint32_t run_said_place(const run_said_table *table);

#endif
