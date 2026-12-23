#ifndef SYSTEMS_FACTORY_WORK_RUN_CATALOG_RUN_BRIEF_EVENTS_H
#define SYSTEMS_FACTORY_WORK_RUN_CATALOG_RUN_BRIEF_EVENTS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    RUN_BRIEF_WANTED_BYTES = 24,
    RUN_BRIEF_BASED_BYTES = 48,
    RUN_BRIEF_COMPOSE_BYTES = 120,
    RUN_BRIEF_READY_BYTES = 96,
    RUN_BRIEF_FAILED_BYTES = 24,
    RUN_BRIEF_TITLED_BYTES = 16,
    RUN_BRIEF_TITLE_KEPT = 200,
    RUN_BRIEF_HEX = 40,
    RUN_BRIEF_HASH_BYTES = 32,
    RUN_BRIEF_COMPOSE_RESERVED = 4,
    RUN_BRIEF_FAILED_RESERVED = 6,
    RUN_BRIEF_TITLED_RESERVED = 6,
    RUN_BRIEF_LAST_STEP = 4,
    RUN_BRIEF_TEXT_MAX = 49152
};

enum {
    RUN_BRIEF_WHY_BAD = 1,
    RUN_BRIEF_WHY_TAKEN = 2,
    RUN_BRIEF_WHY_FULL = 3,
    RUN_BRIEF_WHY_REFUSED = 4,
    RUN_BRIEF_WHY_EXIT = 5,
    RUN_BRIEF_WHY_ENDED = 6,
    RUN_BRIEF_WHY_OUTPUT = 7,
    RUN_BRIEF_WHY_ISSUE = 8,
    RUN_BRIEF_WHY_NO_DONE = 9,
    RUN_BRIEF_WHY_RULES = 10,
    RUN_BRIEF_WHY_STORE = 11,
    RUN_BRIEF_WHY_STOPPED = 12,
    RUN_BRIEF_WHY_OUTSIDER = 13,
    RUN_BRIEF_WHY_PULL = 14
};

typedef struct run_brief_wanted {
    uint64_t run_id;
    uint64_t task_id;
    uint32_t wall_limit_ms;
    uint32_t issue;
} run_brief_wanted;

typedef struct run_brief_based {
    uint64_t run_id;
    char base[RUN_BRIEF_HEX];
} run_brief_based;

typedef struct run_brief_compose {
    uint64_t run_id;
    uint32_t issue;
    uint8_t reserved[RUN_BRIEF_COMPOSE_RESERVED];
    uint8_t card[RUN_BRIEF_HASH_BYTES];
    uint8_t rules[RUN_BRIEF_HASH_BYTES];
    char base[RUN_BRIEF_HEX];
} run_brief_compose;

typedef struct run_brief_ready {
    uint64_t run_id;
    uint64_t task_id;
    uint32_t bytes;
    uint32_t issue;
    uint8_t hash[RUN_BRIEF_HASH_BYTES];
    char base[RUN_BRIEF_HEX];
} run_brief_ready;

typedef struct run_brief_failed {
    uint64_t run_id;
    uint64_t task_id;
    uint8_t step;
    uint8_t reason;
    uint8_t reserved[RUN_BRIEF_FAILED_RESERVED];
} run_brief_failed;

typedef struct run_brief_titled {
    uint64_t run_id;
    uint16_t title_bytes;
    uint8_t reserved[RUN_BRIEF_TITLED_RESERVED];
} run_brief_titled;

_Static_assert(sizeof(run_brief_wanted) == RUN_BRIEF_WANTED_BYTES, "run.brief.wanted is 24 bytes");
_Static_assert(offsetof(run_brief_wanted, issue) == 20, "run.brief.wanted.issue at 20");
_Static_assert(sizeof(run_brief_based) == RUN_BRIEF_BASED_BYTES, "run.brief.based is 48 bytes");
_Static_assert(sizeof(run_brief_compose) == RUN_BRIEF_COMPOSE_BYTES, "run.brief.compose is 120 bytes");
_Static_assert(offsetof(run_brief_compose, base) == 80, "run.brief.compose.base at 80");
_Static_assert(sizeof(run_brief_ready) == RUN_BRIEF_READY_BYTES, "run.brief.ready is 96 bytes");
_Static_assert(offsetof(run_brief_ready, hash) == 24, "run.brief.ready.hash at 24");
_Static_assert(sizeof(run_brief_failed) == RUN_BRIEF_FAILED_BYTES, "run.brief.failed is 24 bytes");

_Static_assert(sizeof(run_brief_titled) == RUN_BRIEF_TITLED_BYTES, "run.brief.titled is 16 bytes");

extern const ev_entry run_brief_wanted_entry;
extern const ev_entry run_brief_based_entry;
extern const ev_entry run_brief_compose_entry;
extern const ev_entry run_brief_ready_entry;
extern const ev_entry run_brief_failed_entry;
extern const ev_entry run_brief_titled_entry;

#endif
