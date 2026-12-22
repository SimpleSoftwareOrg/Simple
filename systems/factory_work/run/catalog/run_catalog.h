#ifndef SYSTEMS_FACTORY_WORK_RUN_CATALOG_RUN_CATALOG_H
#define SYSTEMS_FACTORY_WORK_RUN_CATALOG_RUN_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    RUN_SCOPE = 3,
    RUN_WANTED = RUN_SCOPE * EV_SCOPE_KINDS + 0,
    RUN_REFUSED = RUN_SCOPE * EV_SCOPE_KINDS + 1,
    RUN_LOST = RUN_SCOPE * EV_SCOPE_KINDS + 2,
    RUN_PROC_START_WANTED = RUN_SCOPE * EV_SCOPE_KINDS + 3,
    RUN_PROC_STARTED = RUN_SCOPE * EV_SCOPE_KINDS + 4,
    RUN_PROC_OUTPUT_STORED = RUN_SCOPE * EV_SCOPE_KINDS + 5,
    RUN_PROC_EXITED = RUN_SCOPE * EV_SCOPE_KINDS + 6,
    RUN_PROC_KILL_WANTED = RUN_SCOPE * EV_SCOPE_KINDS + 7,
    RUN_PROC_KILLED = RUN_SCOPE * EV_SCOPE_KINDS + 8,
    RUN_PROC_TIMED_OUT = RUN_SCOPE * EV_SCOPE_KINDS + 9,
    RUN_PROC_UNKNOWN = RUN_SCOPE * EV_SCOPE_KINDS + 10,
    RUN_PROC_START_REFUSED = RUN_SCOPE * EV_SCOPE_KINDS + 11,
    RUN_CLOCK_TICK = RUN_SCOPE * EV_SCOPE_KINDS + 12,
    RUN_CLOCK_WAKE = RUN_SCOPE * EV_SCOPE_KINDS + 13,
    RUN_CONTAINER_WANTED = RUN_SCOPE * EV_SCOPE_KINDS + 14,
    RUN_CONTAINER_STOP = RUN_SCOPE * EV_SCOPE_KINDS + 15
};

enum { RUN_WANTED_BYTES = 64, RUN_REFUSED_BYTES = 24, RUN_LOST_BYTES = 40 };

enum { RUN_CONTAINER_WANTED_BYTES = 24, RUN_CONTAINER_STOP_BYTES = 8 };

enum { RUN_REFUSED_AT_CAPACITY = 1, RUN_REFUSED_DUPLICATE = 2 };

enum { RUN_LOST_RESTARTED = 1, RUN_LOST_DEADLINE = 2 };

typedef struct run_wanted {
    uint64_t run_id;
    uint64_t task_id;
    uint32_t wall_limit_ms;
    uint32_t cpu_limit_ms;
    uint64_t mem_limit_bytes;
    uint64_t output_limit_bytes;
    uint32_t output_limit_chunks;
    uint16_t arg_count;
    uint16_t program_bytes;
    uint16_t cwd_bytes;
    uint16_t cred_ref_bytes;
    uint32_t args_bytes;
    uint8_t stream_mask;
    uint8_t reserved[7];
} run_wanted;

typedef struct run_refused {
    uint64_t run_id;
    uint64_t task_id;
    uint8_t reason;
    uint8_t reserved[7];
} run_refused;

typedef struct run_lost {
    uint64_t task_id;
    uint64_t run_id;
    uint64_t request_seq;
    uint64_t starts;
    uint16_t request_kind;
    uint8_t reason;
    uint8_t reserved[5];
} run_lost;

typedef struct run_container_wanted {
    uint64_t run_id;
    uint64_t task_id;
    uint32_t wall_limit_ms;
    uint8_t reserved[4];
} run_container_wanted;

typedef struct run_container_stop {
    uint64_t run_id;
} run_container_stop;

_Static_assert(sizeof(run_wanted) == RUN_WANTED_BYTES, "run.wanted is 64 bytes");
_Static_assert(sizeof(run_container_wanted) == RUN_CONTAINER_WANTED_BYTES, "run.container.wanted is 24 bytes");
_Static_assert(offsetof(run_container_wanted, wall_limit_ms) == 16, "run.container.wanted.wall_limit_ms at 16");
_Static_assert(sizeof(run_container_stop) == RUN_CONTAINER_STOP_BYTES, "run.container.stop is 8 bytes");
_Static_assert(offsetof(run_wanted, wall_limit_ms) == 16, "run.wanted.wall_limit_ms at 16");
_Static_assert(offsetof(run_wanted, arg_count) == 44, "run.wanted.arg_count at 44");
_Static_assert(offsetof(run_wanted, args_bytes) == 52, "run.wanted.args_bytes at 52");
_Static_assert(offsetof(run_wanted, stream_mask) == 56, "run.wanted.stream_mask at 56");
_Static_assert(sizeof(run_refused) == RUN_REFUSED_BYTES, "run.refused is 24 bytes");
_Static_assert(offsetof(run_refused, reason) == 16, "run.refused.reason at 16");
_Static_assert(sizeof(run_lost) == RUN_LOST_BYTES, "run.lost is 40 bytes");
_Static_assert(offsetof(run_lost, request_kind) == 32, "run.lost.request_kind at 32");
_Static_assert(offsetof(run_lost, reason) == 34, "run.lost.reason at 34");

extern const ev_entry run_wanted_entry;
extern const ev_entry run_refused_entry;
extern const ev_entry run_lost_entry;
extern const ev_entry run_container_wanted_entry;
extern const ev_entry run_container_stop_entry;
extern const ev_catalog factory_run_catalog;

#endif
