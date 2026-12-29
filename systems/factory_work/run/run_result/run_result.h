#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_RESULT_RUN_RESULT_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_RESULT_RUN_RESULT_H

#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/patch/patch.h"
#include "systems/factory_work/run/report/report.h"

enum {
    RUN_RESULT_SLOTS = 4,
    RUN_RESULT_ENDING_WANTS = 2,
    RUN_RESULT_IDS = 4,
    RUN_RESULT_HASH = 32,
    RUN_RESULT_STREAMS = 2,
    RUN_RESULT_STREAM_MASK = 3,
    RUN_RESULT_WALL_MS = 120000,
    RUN_RESULT_CLEAR_WALL_MS = 60000,
    RUN_RESULT_RETRY_S = 30,
    RUN_RESULT_HARVEST_NAMES = 2,
    RUN_RESULT_PATCH_MAX = 262144,
    RUN_RESULT_REPORT_MAX = 16384,
    RUN_RESULT_TAIL_MAX = 256,
    RUN_RESULT_SCAN_ARGS = 2,
    RUN_RESULT_SCAN_WALL_MS = 60000,
    RUN_RESULT_SCAN_FOUND = 1
};

enum {
    RUN_RESULT_SLOT_FREE = 0,
    RUN_RESULT_SLOT_WAITING = 1,
    RUN_RESULT_SLOT_CHECKING = 2,
    RUN_RESULT_SLOT_SCANNING = 3,
    RUN_RESULT_SLOT_REMOVING = 4,
    RUN_RESULT_SLOT_HELD = 5,
    RUN_RESULT_SLOT_QUEUED = 6
};

enum {
    RUN_RESULT_WHY_BAD = 1,
    RUN_RESULT_WHY_FULL = 3,
    RUN_RESULT_WHY_REFUSED = 4,
    RUN_RESULT_WHY_EXIT = 5,
    RUN_RESULT_WHY_ENDED = 6,
    RUN_RESULT_WHY_OUTPUT = 7,
    RUN_RESULT_WHY_STORE = 9,
    RUN_RESULT_WHY_SECRET = 10,
    RUN_RESULT_WHY_UNCHECKED = 11,
    RUN_RESULT_WHY_CONTAINER = 12
};

enum { RUN_RESULT_OUT = 0, RUN_RESULT_ERR = 1 };

enum { RUN_RESULT_AGAIN_HARVEST = 1, RUN_RESULT_AGAIN_SCAN = 2 };

typedef struct run_result_slot {
    uint64_t run_id;
    uint64_t task_id;
    uint64_t clear_id;
    uint32_t bytes[RUN_RESULT_STREAMS];
    uint32_t chunks[RUN_RESULT_STREAMS];
    uint8_t state;
    uint8_t again;
    uint8_t harvest_left;
    uint8_t reported;
    uint8_t left_s;
    uint8_t fresh;
    uint8_t redo;
    uint8_t pad[1];
    uint8_t hash[RUN_RESULT_STREAMS][RUN_RESULT_HASH];
} run_result_slot;

_Static_assert(sizeof(run_result_slot) == 112, "a result slot is 112 bytes");

typedef struct run_result_table {
    run_result_slot slots[RUN_RESULT_SLOTS];
    uint32_t wake_s;
    uint32_t reserved;
} run_result_table;

typedef struct run_result_state {
    run_result_table table;
} run_result_state;

typedef struct run_result_room {
    patch_sum sum;
    report_reader reader;
    report agent;
} run_result_room;

enum { RUN_RESULT_SCRATCH_BYTES = sizeof(run_result_room) };

__attribute__((warn_unused_result)) uint32_t run_result_index(const run_result_table *table, uint64_t run_id);
__attribute__((warn_unused_result)) uint32_t run_result_step_index(const run_result_table *table, uint64_t step_id, uint8_t state);
__attribute__((warn_unused_result)) uint32_t run_result_free_slot(const run_result_table *table);
__attribute__((warn_unused_result)) bool run_result_task_held(const run_result_table *table, uint64_t task_id);
__attribute__((warn_unused_result)) uint32_t run_result_unplaced_index(const run_result_table *table, uint64_t step_id);
__attribute__((warn_unused_result)) bool run_result_waits(const run_result_slot *slot);

extern const ev_module run_result_module;
extern const clockwake_probe run_result_clock_probe;

__attribute__((warn_unused_result)) uint8_t run_result_left_after(const run_result_slot *slot, const clock_tick *tick);
__attribute__((warn_unused_result)) clockwake_need run_result_need(const run_result_table *table);

#endif
