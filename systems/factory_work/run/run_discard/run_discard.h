#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_DISCARD_RUN_DISCARD_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_DISCARD_RUN_DISCARD_H

#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/steps/steps.h"

enum {
    RUN_DISCARD_SLOTS = 4,
    RUN_DISCARD_STEPS = 4,
    RUN_DISCARD_WALL_MS = 300000,
    RUN_DISCARD_STREAMS = 3,
    RUN_DISCARD_TAIL_MAX = 48,
    RUN_DISCARD_SLOT_RESERVED = 5,
    RUN_DISCARD_SLOT_BYTES = 24,
    RUN_DISCARD_TABLE_BYTES = 96
};

enum { RUN_DISCARD_FREE = 0, RUN_DISCARD_WORKING = 1 };

typedef struct run_discard_slot {
    uint64_t run_id;
    uint64_t seq;
    uint8_t state;
    uint8_t step;
    uint8_t reason;
    uint8_t reserved[RUN_DISCARD_SLOT_RESERVED];
} run_discard_slot;

typedef struct run_discard_table {
    run_discard_slot slots[RUN_DISCARD_SLOTS];
} run_discard_table;

_Static_assert(RUN_DISCARD_STEPS == STEPS_DISCARD_LAST - STEPS_DISCARD_FIRST + 1, "one step id field per step");
_Static_assert(sizeof(run_discard_slot) == RUN_DISCARD_SLOT_BYTES, "a discard slot is 24 bytes");
_Static_assert(sizeof(run_discard_table) == RUN_DISCARD_TABLE_BYTES, "the discard table is 96 bytes");

typedef struct run_discard_state {
    run_discard_table table;
} run_discard_state;

extern const ev_module run_discard_module;
extern const char *const run_discard_programs[RUN_DISCARD_STEPS];

__attribute__((warn_unused_result)) uint32_t run_discard_free_slot(const run_discard_table *table);
__attribute__((warn_unused_result)) uint32_t run_discard_step_index(const run_discard_table *table, uint64_t step_id);
__attribute__((warn_unused_result)) uint8_t run_discard_refusal(const run_discard_table *table, uint64_t run_id);
__attribute__((warn_unused_result)) uint8_t run_discard_verdict(const proc_exited *exited);
__attribute__((warn_unused_result)) run_discard_slot run_discard_after(const run_discard_slot *slot, uint8_t why);

#endif
