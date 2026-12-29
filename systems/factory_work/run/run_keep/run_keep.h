#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_KEEP_RUN_KEEP_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_KEEP_RUN_KEEP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    RUN_KEEP_SLOTS = 32,
    RUN_KEEP_ACTIVE_MAX = 17,
    RUN_KEEP_HELPERS_MAX = 4,
    RUN_KEEP_LOSS_MAX = 4,
    RUN_KEEP_TICK_MAX = 4,
    RUN_KEEP_LIVE_MAX = RUN_KEEP_ACTIVE_MAX + RUN_KEEP_HELPERS_MAX,
    RUN_KEEP_MARGIN_S = 8,
    RUN_KEEP_GRACE_MS = 5000,
    RUN_KEEP_MS_PER_S = 1000,
    RUN_KEEP_US_PER_MS = 1000,
    RUN_KEEP_STREAMS = 2,
    RUN_KEEP_PROJECTS = 128,
    RUN_KEEP_SCRATCH_BYTES = 4208
};

enum {
    RUN_STATE_FREE = 0,
    RUN_STATE_REQUESTED = 1,
    RUN_STATE_STARTED = 2,
    RUN_STATE_EXITED = 3,
    RUN_STATE_KILLED = 4,
    RUN_STATE_TIMED_OUT = 5,
    RUN_STATE_UNKNOWN = 6,
    RUN_STATE_REFUSED = 7,
    RUN_STATE_COUNT = 8
};

typedef struct run_slot {
    uint64_t run_id;
    uint64_t task_id;
    uint64_t request_seq;
    uint64_t kill_seq;
    uint64_t starts;
    uint32_t left_s;
    uint8_t state;
    uint8_t killing;
    uint8_t fresh;
    uint8_t unreported;
    uint32_t chunks[RUN_KEEP_STREAMS];
    uint32_t last_index[RUN_KEEP_STREAMS];
} run_slot;

typedef struct run_keep_project {
    uint64_t run_id;
    uint32_t project;
    uint32_t reserved;
} run_keep_project;

typedef struct run_keep_projects {
    uint64_t dropped;
    uint32_t used;
    uint32_t next;
    run_keep_project rows[RUN_KEEP_PROJECTS];
} run_keep_projects;

typedef struct run_table {
    uint64_t starts;
    uint32_t wake_s;
    uint32_t refused;
    uint32_t strays;
    uint32_t dropped;
    uint32_t counts[RUN_STATE_COUNT];
    run_slot slots[RUN_KEEP_SLOTS];
    run_keep_projects projects;
} run_table;

_Static_assert(sizeof(run_slot) == 64, "a run slot is 64 bytes");
_Static_assert(offsetof(run_slot, left_s) == 40, "run_slot.left_s at 40");
_Static_assert(offsetof(run_slot, chunks) == 48, "run_slot.chunks at 48");
_Static_assert(offsetof(run_table, slots) == 56, "the slots start at 56");
_Static_assert(sizeof(run_table) == 4168, "the run table is 4,168 bytes");

typedef struct run_keep_state {
    run_table table;
} run_keep_state;

extern const ev_module run_keep_module;
extern const clockwake_probe run_keep_clock_probe;

__attribute__((warn_unused_result)) const run_slot *run_keep_find(const run_table *table, uint64_t run_id);
__attribute__((warn_unused_result)) uint32_t run_keep_project_of(const run_table *table, uint64_t run_id);
__attribute__((warn_unused_result)) uint32_t run_keep_of_task(const run_table *table, uint64_t task_id, uint64_t *run_ids, uint32_t capacity);
__attribute__((warn_unused_result)) bool run_keep_last_output(const run_slot *slot, uint8_t stream, uint32_t *index);
__attribute__((warn_unused_result)) uint32_t run_keep_count(const run_table *table, uint8_t state);
__attribute__((warn_unused_result)) uint32_t run_keep_active(const run_table *table);
__attribute__((warn_unused_result)) uint32_t run_keep_helpers(const run_table *table);
__attribute__((warn_unused_result)) uint64_t run_keep_helper_id(uint64_t run_id);
__attribute__((warn_unused_result)) uint64_t run_keep_target_of(uint64_t run_id);
__attribute__((warn_unused_result)) bool run_keep_is_helper(uint64_t run_id);
__attribute__((warn_unused_result)) clockwake_need run_keep_need(const run_table *table);
__attribute__((warn_unused_result)) clockwake_need run_keep_need_view(const ev_view *view, int64_t time_us);

#endif
