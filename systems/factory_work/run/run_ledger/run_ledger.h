#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_LEDGER_RUN_LEDGER_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_LEDGER_RUN_LEDGER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

enum { RUN_LEDGER_ROWS = 64, RUN_LEDGER_ROW_BYTES = 432, RUN_LEDGER_BOOK_BYTES = 27664, RUN_LEDGER_RESERVED = 1 };

enum {
    RUN_PHASE_FREE = 0, RUN_PHASE_PREPARING = 1, RUN_PHASE_RUNNING = 2, RUN_PHASE_HARVESTING = 3, RUN_PHASE_READY = 4,
    RUN_PHASE_PUBLISHING = 5, RUN_PHASE_PUBLISHED = 6, RUN_PHASE_FAILED = 7, RUN_PHASE_DISCARDING = 8, RUN_PHASE_DISCARDED = 9
};

enum {
    RUN_STAGE_NONE = 0, RUN_STAGE_BRIEF = 1, RUN_STAGE_CLONE = 2, RUN_STAGE_RUN = 3, RUN_STAGE_HARVEST = 4, RUN_STAGE_PUBLISH = 5,
    RUN_STAGE_DISCARD = 6
};

enum {
    RUN_ENDING_NONE = 0, RUN_ENDING_LOST = 1, RUN_ENDING_STOPPED = 2, RUN_ENDING_CRASHED = 3, RUN_ENDING_TIMEOUT = 4,
    RUN_ENDING_QUOTA = 5, RUN_ENDING_FAILED = 6, RUN_ENDING_EMPTY = 7, RUN_ENDING_REFUSED = 8, RUN_ENDING_KINDS = 9
};

typedef struct run_ledger_row {
    uint64_t run_id;
    int64_t asked_us;
    int64_t started_us;
    int64_t ended_us;
    uint64_t tokens[RUN_AGENT_TOKEN_KINDS];
    uint64_t cost_micro;
    uint32_t issue;
    uint32_t wall_limit_ms;
    uint32_t added;
    uint32_t removed;
    uint32_t patch_bytes;
    uint32_t pull;
    int32_t exit_code;
    uint16_t files;
    uint16_t total;
    uint16_t passed;
    uint16_t failed;
    uint8_t phase;
    uint8_t outcome;
    uint8_t cause;
    uint8_t stage;
    uint8_t reason;
    uint8_t verdict;
    uint8_t pull_state;
    uint8_t has_report;
    char base[RUN_CLONE_HEX];
    uint8_t patch[RUN_OUTPUT_HASH_BYTES];
    uint8_t report[RUN_OUTPUT_HASH_BYTES];
    uint8_t merge;
    uint8_t reserved[RUN_LEDGER_RESERVED];
    uint16_t title_bytes;
    char title[RUN_BRIEF_TITLE_KEPT];
} run_ledger_row;

typedef struct run_ledger_book {
    uint32_t used;
    uint32_t evicted;
    uint32_t limit;
    uint32_t unused;
    run_ledger_row rows[RUN_LEDGER_ROWS];
} run_ledger_book;

typedef struct run_ledger_state {
    run_ledger_book book;
} run_ledger_state;

_Static_assert(sizeof(run_ledger_row) == RUN_LEDGER_ROW_BYTES, "a run ledger row is 432 bytes");
_Static_assert(sizeof(run_ledger_book) == RUN_LEDGER_BOOK_BYTES, "the run ledger book is 27,664 bytes");
_Static_assert(sizeof(run_ledger_state) == RUN_LEDGER_BOOK_BYTES, "the run ledger state is 27,664 bytes");

extern const ev_module run_ledger_module;

const run_ledger_row *run_ledger_find(const run_ledger_book *book, uint64_t run_id);
const run_ledger_row *run_ledger_newest(const run_ledger_book *book);
const run_ledger_row *run_ledger_live(const run_ledger_book *book);
uint32_t run_ledger_limit(const run_ledger_book *book);
uint32_t run_ledger_working(const run_ledger_book *book);
const run_ledger_row *run_ledger_working_newest(const run_ledger_book *book);
const run_ledger_row *run_ledger_working_on(const run_ledger_book *book, uint32_t issue);
bool run_ledger_can(const run_ledger_row *row, uint8_t verb);
uint8_t run_ledger_ending(const run_ledger_row *row);
uint32_t run_ledger_seconds(const run_ledger_row *row, int64_t now_us);

#endif
