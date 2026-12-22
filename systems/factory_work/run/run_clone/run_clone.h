#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_CLONE_RUN_CLONE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_CLONE_RUN_CLONE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/clone/clone.h"

enum {
    RUN_CLONE_SLOTS = 8,
    RUN_CLONE_STEP_WALL_MS = 300000,
    RUN_CLONE_STREAMS = 3,
    RUN_CLONE_TAIL_MAX = 128,
    RUN_CLONE_GRACE_MS = 5000,
    RUN_CLONE_SLOT_BYTES = 120,
    RUN_CLONE_TABLE_BYTES = 976
};

enum { RUN_CLONE_SLOT_FREE = 0, RUN_CLONE_SLOT_WORKING = 1, RUN_CLONE_SLOT_DONE = 2, RUN_CLONE_SLOT_FAILED = 3 };

typedef struct run_clone_slot {
    uint64_t run_id;
    uint64_t task_id;
    uint64_t size_bytes;
    uint64_t age;
    uint32_t wall_limit_ms;
    uint8_t state;
    uint8_t step;
    uint8_t sized;
    uint8_t why;
    char asked[RUN_CLONE_HEX];
    char base[RUN_CLONE_HEX];
} run_clone_slot;

typedef struct run_clone_table {
    uint64_t claims;
    uint32_t refused;
    uint32_t reserved;
    run_clone_slot slots[RUN_CLONE_SLOTS];
} run_clone_table;

_Static_assert(RUN_CLONE_HEX == CLONE_HEX_BYTES, "a base is one sha1 in hex");
_Static_assert(RUN_CLONE_LAST_STEP == CLONE_STEP_GATE, "the last step is the gate step");
_Static_assert(sizeof(run_clone_slot) == RUN_CLONE_SLOT_BYTES, "a clone slot is 120 bytes");
_Static_assert(sizeof(run_clone_table) == RUN_CLONE_TABLE_BYTES, "the clone table is 976 bytes");

typedef struct run_clone_state {
    run_clone_table table;
} run_clone_state;

extern const ev_module run_clone_module;

bool run_clone_has_asked(const run_clone_slot *slot);
bool run_clone_asked_ok(const run_clone_wanted *want);
run_clone_slot run_clone_fresh(const run_clone_wanted *want, uint64_t age);
uint32_t run_clone_index(const run_clone_table *table, uint64_t run_id);
uint32_t run_clone_step_index(const run_clone_table *table, uint64_t step_id);
uint32_t run_clone_room(const run_clone_table *table);
uint8_t run_clone_refusal(const run_clone_table *table, const run_clone_wanted *want);
uint8_t run_clone_verdict(const run_clone_slot *slot, const proc_exited *exited);

#endif
