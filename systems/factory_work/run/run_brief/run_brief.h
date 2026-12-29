#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_BRIEF_RUN_BRIEF_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_BRIEF_RUN_BRIEF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/brief/brief.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

enum {
    RUN_BRIEF_SLOTS = 8,
    RUN_BRIEF_GRACE_MS = 5000,
    RUN_BRIEF_STEP_WALL_MS = 120000,
    RUN_BRIEF_STREAMS = 3,
    RUN_BRIEF_TAIL_MAX = 128,
    RUN_BRIEF_RULE_FILES = 2,
    RUN_BRIEF_SLOT_BYTES = 176,
    RUN_BRIEF_NOTES = 4,
    RUN_BRIEF_NOTE_BYTES = 2104,
    RUN_BRIEF_NOTE_RESERVED = 6,
    RUN_BRIEF_SCAN_FOUND = 1,
    RUN_BRIEF_GIT_NO_FILE = 128,
    RUN_BRIEF_TABLE_BYTES = 9848
};

enum { RUN_BRIEF_SLOT_FREE = 0, RUN_BRIEF_SLOT_WORKING = 1, RUN_BRIEF_SLOT_DONE = 2, RUN_BRIEF_SLOT_FAILED = 3 };

enum { RUN_BRIEF_HAS_CARD = 1, RUN_BRIEF_HAS_RULES = 2, RUN_BRIEF_HAS_NOTE = 4 };

typedef struct run_brief_slot {
    uint64_t run_id;
    uint64_t task_id;
    uint64_t age;
    uint32_t wall_limit_ms;
    uint32_t issue;
    uint32_t bytes;
    uint8_t state;
    uint8_t step;
    uint8_t why;
    uint8_t has;
    uint8_t card[RUN_BRIEF_HASH_BYTES];
    uint8_t rules[RUN_BRIEF_HASH_BYTES];
    uint8_t hash[RUN_BRIEF_HASH_BYTES];
    char base[RUN_BRIEF_HEX];
} run_brief_slot;

typedef struct run_brief_note {
    uint64_t run_id;
    uint16_t bytes;
    uint8_t reserved[RUN_BRIEF_NOTE_RESERVED];
    char base[RUN_BRIEF_HEX];
    char text[BRIEF_NOTE_MAX];
} run_brief_note;

typedef struct run_brief_table {
    uint64_t claims;
    uint64_t unplaced;
    uint32_t refused;
    uint32_t reserved;
    run_brief_slot slots[RUN_BRIEF_SLOTS];
    run_brief_note notes[RUN_BRIEF_NOTES];
} run_brief_table;

typedef struct run_brief_state {
    run_brief_table table;
} run_brief_state;

typedef struct run_brief_room {
    brief_reader reader;
    brief_card card;
    char text[BRIEF_TEXT_MAX];
} run_brief_room;

enum { RUN_BRIEF_SCRATCH_BYTES = sizeof(run_brief_room) };

_Static_assert(RUN_BRIEF_HEX == BRIEF_HEX_BYTES, "a base is one sha1 in hex");
_Static_assert(RUN_BRIEF_HASH_BYTES == BRIEF_HASH_BYTES, "a brief hash is one sha256");
_Static_assert(RUN_BRIEF_HASH_BYTES == PROC_HASH_BYTES, "an output hash is one sha256");
_Static_assert(RUN_BRIEF_HASH_BYTES == IO_HASH_BYTES, "a blob hash is one sha256");
_Static_assert(RUN_BRIEF_LAST_STEP == BRIEF_STEP_SCAN, "the highest step is the scan step");
_Static_assert(RUN_BRIEF_NOTES >= RUN_RUNS_MAX, "a place for the note of every run at once");
_Static_assert(RUN_NOTE_MAX == BRIEF_NOTE_MAX, "the catalog and the helper agree on the note's size");
_Static_assert(RUN_FOLLOW_HEX == RUN_BRIEF_HEX, "the base of a follow-up run is one sha1 in hex");
_Static_assert(RUN_BRIEF_TEXT_MAX == BRIEF_TEXT_MAX, "the catalog and the helper agree on the brief's size");
_Static_assert(RUN_BRIEF_TEXT_MAX <= IO_BLOB_PART_MAX, "a brief fits one blob part");
_Static_assert(sizeof(run_brief_slot) == RUN_BRIEF_SLOT_BYTES, "a brief slot is 176 bytes");
_Static_assert(sizeof(run_brief_note) == RUN_BRIEF_NOTE_BYTES, "a note place is 2,104 bytes");
_Static_assert(sizeof(run_brief_table) == RUN_BRIEF_TABLE_BYTES, "the brief table is 9,848 bytes");

extern const ev_module run_brief_module;

__attribute__((warn_unused_result)) run_brief_slot run_brief_fresh(const run_brief_wanted *want, uint64_t age);
__attribute__((warn_unused_result)) uint32_t run_brief_index(const run_brief_table *table, uint64_t run_id);
__attribute__((warn_unused_result)) uint32_t run_brief_step_index(const run_brief_table *table, uint64_t step_id);
__attribute__((warn_unused_result)) uint32_t run_brief_free_slot(const run_brief_table *table);
__attribute__((warn_unused_result)) const run_brief_note *run_brief_note_of(const run_brief_table *table, uint64_t run_id);
__attribute__((warn_unused_result)) uint32_t run_brief_note_room(const run_brief_table *table, uint64_t run_id);
__attribute__((warn_unused_result)) uint8_t run_brief_next(const run_brief_slot *slot);
__attribute__((warn_unused_result)) uint8_t run_brief_refusal(const run_brief_table *table, const run_brief_wanted *want);
__attribute__((warn_unused_result)) uint8_t run_brief_verdict(const run_brief_slot *slot, const proc_exited *exited);

#endif
