#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_PUBLISH_RUN_PUBLISH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_PUBLISH_RUN_PUBLISH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/publish/publish.h"
#include "systems/factory_work/run/steps/steps.h"

enum {
    RUN_PUBLISH_SLOTS = 2,
    RUN_PUBLISH_STEP_WALL_MS = 120000,
    RUN_PUBLISH_LONG_WALL_MS = 300000,
    RUN_PUBLISH_STREAMS = 3,
    RUN_PUBLISH_TAIL_MAX = 224,
    RUN_PUBLISH_ENDED = 16,
    RUN_PUBLISH_SCAN_FOUND = 1,
    RUN_PUBLISH_SLOT_RESERVED = 4,
    RUN_PUBLISH_SLOT_BYTES = 216,
    RUN_PUBLISH_TABLE_BYTES = 448
};

enum {
    RUN_PUBLISH_SLOT_FREE = 0,
    RUN_PUBLISH_SLOT_WORKING = 1,
    RUN_PUBLISH_SLOT_DONE = 2,
    RUN_PUBLISH_SLOT_FAILED = 3
};

enum { RUN_PUBLISH_HAS_MESSAGE = 1, RUN_PUBLISH_HAS_REQUEST = 2, RUN_PUBLISH_HAS_BOTH = 3, RUN_PUBLISH_HAS_FOUND = 4 };

typedef struct run_publish_slot {
    uint64_t run_id;
    uint64_t seq;
    uint64_t age;
    uint32_t issue;
    uint32_t pull;
    uint8_t state;
    uint8_t step;
    uint8_t why;
    uint8_t has;
    uint8_t reserved[RUN_PUBLISH_SLOT_RESERVED];
    char base[RUN_RESULT_HEX];
    uint8_t patch[RUN_RESULT_HASH_BYTES];
    uint8_t message[RUN_RESULT_HASH_BYTES];
    uint8_t request[RUN_RESULT_HASH_BYTES];
    char head[RUN_RESULT_HEX];
} run_publish_slot;

typedef struct run_publish_table {
    uint64_t claims;
    uint32_t refused;
    uint32_t reserved;
    run_publish_slot slots[RUN_PUBLISH_SLOTS];
} run_publish_table;

typedef struct run_publish_state {
    run_publish_table table;
} run_publish_state;

typedef struct run_publish_room {
    report_reader reader;
    report agent;
    patch_sum sum;
    publish_room texts;
    char message[PUBLISH_MESSAGE_MAX];
} run_publish_room;

enum { RUN_PUBLISH_SCRATCH_BYTES = sizeof(run_publish_room) };

_Static_assert(RUN_RESULT_HEX == PUBLISH_HEAD_HEX, "a commit is one sha1 in hex");
_Static_assert(RUN_RESULT_HASH_BYTES == PUBLISH_HASH_BYTES, "a patch hash is one sha256");
_Static_assert(RUN_RESULT_HASH_BYTES == IO_HASH_BYTES, "a blob hash is one sha256");
_Static_assert(RUN_PUBLISH_LAST_STEP == PUBLISH_STEP_SCAN, "the last step number looks for the key in what is sent");
_Static_assert(STEPS_PUBLISH_FIRST + PUBLISH_STEP_SCAN == STEPS_PUBLISH_LAST, "every step has a field");
_Static_assert(PUBLISH_REQUEST_MAX <= IO_BLOB_PART_MAX, "a request fits one blob part");
_Static_assert(sizeof(run_publish_slot) == RUN_PUBLISH_SLOT_BYTES, "a publish slot is 216 bytes");
_Static_assert(offsetof(run_publish_slot, head) == 176, "run_publish_slot.head at 176");
_Static_assert(sizeof(run_publish_table) == RUN_PUBLISH_TABLE_BYTES, "the publish table is 448 bytes");

extern const ev_module run_publish_module;

__attribute__((warn_unused_result)) run_publish_slot run_publish_fresh(const run_publish_wanted *want, uint64_t seq);
__attribute__((warn_unused_result)) uint32_t run_publish_index(const run_publish_table *table, uint64_t run_id);
__attribute__((warn_unused_result)) uint32_t run_publish_step_index(const run_publish_table *table, uint64_t step_id);
__attribute__((warn_unused_result)) uint32_t run_publish_asked_index(const run_publish_table *table, uint64_t step_id);
__attribute__((warn_unused_result)) uint32_t run_publish_store_index(const run_publish_table *table, uint64_t step_id);
__attribute__((warn_unused_result)) uint32_t run_publish_free_slot(const run_publish_table *table);
__attribute__((warn_unused_result)) uint8_t run_publish_refusal(const run_publish_table *table, const run_publish_wanted *want);
__attribute__((warn_unused_result)) uint8_t run_publish_verdict(const run_publish_slot *slot, const proc_exited *exited);
__attribute__((warn_unused_result)) uint8_t run_publish_next(const run_publish_slot *slot);
__attribute__((warn_unused_result)) uint8_t run_publish_flag(uint8_t step);
__attribute__((warn_unused_result)) bool run_publish_stores(uint8_t step);
__attribute__((warn_unused_result)) bool run_publish_compares(uint8_t step);
__attribute__((warn_unused_result)) bool run_publish_proves(uint8_t step);

#endif
