#ifndef SYSTEMS_FACTORY_WORK_RUN_CATALOG_RUN_LIMIT_EVENTS_H
#define SYSTEMS_FACTORY_WORK_RUN_CATALOG_RUN_LIMIT_EVENTS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    RUN_START_ASKED_BYTES = 24,
    RUN_LIMITS_SET_BYTES = 16,
    RUN_LIMITS_REACHED_BYTES = 16,
    RUN_START_ASKED_RESERVED = 4,
    RUN_LIMITS_SET_RESERVED = 2,
    RUN_LIMITS_REACHED_RESERVED = 3
};

enum { RUN_MINUTE_MS = 60000, RUN_STEPS_DEFAULT = 150, RUN_STEPS_MAX = 500 };

enum { RUN_GIVEN_WALL = 1, RUN_GIVEN_STEPS = 2, RUN_GIVEN_ALL = 3, RUN_GIVEN_LISTED = 4, RUN_GIVEN_MOST = 7 };

enum { RUN_LIMIT_STEPS = 1 };

typedef struct run_start_asked {
    uint64_t call_seq;
    uint32_t issue;
    uint32_t wall_limit_ms;
    uint16_t steps;
    uint8_t given;
    uint8_t source;
    uint8_t reserved[RUN_START_ASKED_RESERVED];
} run_start_asked;

typedef struct run_limits_set {
    uint64_t run_id;
    uint32_t wall_limit_ms;
    uint16_t steps;
    uint8_t reserved[RUN_LIMITS_SET_RESERVED];
} run_limits_set;

typedef struct run_limits_reached {
    uint64_t run_id;
    uint32_t most;
    uint8_t limit;
    uint8_t reserved[RUN_LIMITS_REACHED_RESERVED];
} run_limits_reached;

_Static_assert(sizeof(run_start_asked) == RUN_START_ASKED_BYTES, "run.start.asked is 24 bytes");
_Static_assert(offsetof(run_start_asked, steps) == 16, "run.start.asked.steps at 16");
_Static_assert(offsetof(run_start_asked, given) == 18, "run.start.asked.given at 18");
_Static_assert(sizeof(run_limits_set) == RUN_LIMITS_SET_BYTES, "run.limits.set is 16 bytes");
_Static_assert(offsetof(run_limits_set, steps) == 12, "run.limits.set.steps at 12");
_Static_assert(sizeof(run_limits_reached) == RUN_LIMITS_REACHED_BYTES, "run.limits.reached is 16 bytes");
_Static_assert(offsetof(run_limits_reached, limit) == 12, "run.limits.reached.limit at 12");

extern const ev_entry run_start_asked_entry;
extern const ev_entry run_limits_set_entry;
extern const ev_entry run_limits_reached_entry;

#endif
