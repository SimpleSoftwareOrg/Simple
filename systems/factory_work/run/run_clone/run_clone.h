#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_CLONE_RUN_CLONE_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_CLONE_RUN_CLONE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/clone/clone.h"
#include "systems/factory_work/run/patch/patch.h"

enum {
    RUN_CLONE_SLOTS = 8,
    RUN_CLONE_STEP_WALL_MS = 300000,
    RUN_CLONE_STREAMS = 3,
    RUN_CLONE_TAIL_MAX = 128,
    RUN_CLONE_GRACE_MS = 5000,
    RUN_CLONE_SLOT_BYTES = 128,
    RUN_CLONE_SLOT_RESERVED = 7,
    RUN_CLONE_FOLLOW_BYTES = 48,
    RUN_CLONE_TABLE_BYTES = 1432,
    RUN_CLONE_SCRATCH_BYTES = sizeof(patch_sum)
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
    uint8_t followed;
    uint8_t reserved[RUN_CLONE_SLOT_RESERVED];
} run_clone_slot;

typedef struct run_clone_follow {
    uint64_t run_id;
    uint32_t patch_bytes;
    uint8_t same;
    uint8_t pieces;
    uint8_t reserved[2];
    uint8_t patch[RUN_FOLLOW_HASH_BYTES];
} run_clone_follow;

typedef struct run_clone_table {
    uint64_t claims;
    uint64_t unplaced;
    uint32_t refused;
    uint32_t reserved;
    run_clone_slot slots[RUN_CLONE_SLOTS];
    run_clone_follow follows[RUN_CLONE_SLOTS];
} run_clone_table;

_Static_assert(RUN_CLONE_SLOTS > RUN_RUNS_MAX, "more follow places than runs at once");
_Static_assert(RUN_CLONE_HEX == CLONE_HEX_BYTES, "a base is one sha1 in hex");
_Static_assert(RUN_FOLLOW_HASH_BYTES == PROC_HASH_BYTES, "a patch hash is one sha256");
_Static_assert(RUN_CLONE_LAST_STEP == CLONE_STEP_GATE, "the last step is the gate step");
_Static_assert(RUN_CLONE_STEP_HIGH == CLONE_STEP_DIFF, "the highest step is the diff step");
_Static_assert(sizeof(run_clone_slot) == RUN_CLONE_SLOT_BYTES, "a clone slot is 128 bytes");
_Static_assert(sizeof(run_clone_follow) == RUN_CLONE_FOLLOW_BYTES, "a clone follow place is 48 bytes");
_Static_assert(sizeof(run_clone_table) == RUN_CLONE_TABLE_BYTES, "the clone table is 1432 bytes");

typedef struct run_clone_state {
    run_clone_table table;
} run_clone_state;

extern const ev_module run_clone_module;

__attribute__((warn_unused_result)) bool run_clone_has_asked(const run_clone_slot *slot);
__attribute__((warn_unused_result)) bool run_clone_asked_ok(const run_clone_wanted *want);
__attribute__((warn_unused_result)) run_clone_slot run_clone_fresh(const run_clone_wanted *want, uint64_t age);
__attribute__((warn_unused_result)) uint32_t run_clone_index(const run_clone_table *table, uint64_t run_id);
__attribute__((warn_unused_result)) uint32_t run_clone_step_index(const run_clone_table *table, uint64_t step_id);
__attribute__((warn_unused_result)) uint32_t run_clone_room(const run_clone_table *table);
__attribute__((warn_unused_result)) uint32_t run_clone_follow_index(const run_clone_table *table, uint64_t run_id);
__attribute__((warn_unused_result)) uint32_t run_clone_follow_room(const run_clone_table *table, uint64_t run_id);
__attribute__((warn_unused_result)) uint8_t run_clone_refusal(const run_clone_table *table, const run_clone_wanted *want);
__attribute__((warn_unused_result)) uint8_t run_clone_verdict(const run_clone_slot *slot, const proc_exited *exited);
__attribute__((warn_unused_result)) uint8_t run_clone_diff_verdict(const run_clone_follow *follow);

#endif
