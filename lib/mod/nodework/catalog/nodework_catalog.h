#ifndef LIB_MOD_NODEWORK_CATALOG_NODEWORK_CATALOG_H
#define LIB_MOD_NODEWORK_CATALOG_NODEWORK_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    NODEWORK_DIGEST_BYTES = 32,
    NODEWORK_TRIES_MOST = 32,
    NODEWORK_NODE_LAST = 23,
    NODEWORK_WALL_MOST_MS = 604800000,
    NODEWORK_SUM_MOST = 1024
};

enum { NODEWORK_ACCEPTED = 1, NODEWORK_RUNNING = 2, NODEWORK_ENDED = 3 };

enum {
    NODEWORK_CAUSE_NONE = 0,
    NODEWORK_CAUSE_EXIT = 1,
    NODEWORK_CAUSE_WALL = 2,
    NODEWORK_CAUSE_STOPPED = 3,
    NODEWORK_CAUSE_MEMORY = 4,
    NODEWORK_CAUSE_DISK = 5,
    NODEWORK_CAUSE_REBOOT = 6,
    NODEWORK_CAUSE_LOST = 7
};

enum { NODEWORK_RUN = 1, NODEWORK_STOP = 2, NODEWORK_FORGET = 3 };

enum { NODEWORK_NO_ROOM = 1, NODEWORK_STOPPED = 2, NODEWORK_CLOSED = 3, NODEWORK_OTHER_WORK = 4 };

enum { NODEWORK_PURE = 1, NODEWORK_EXCLUSIVE = 2 };

enum { NODEWORK_HEALTHY = 1, NODEWORK_SUSPECT = 2, NODEWORK_AWAY = 3 };

enum { NODEWORK_BOOK_FULL = 1, NODEWORK_TOO_MANY_TRIES = 2 };

typedef struct nodework_key {
    uint64_t seq;
    uint32_t cluster;
    uint32_t epoch;
} nodework_key;

typedef struct nodework_demand {
    uint64_t memory_bytes;
    uint64_t disk_bytes;
    uint64_t network_bytes;
    uint32_t cpu_milli;
    uint32_t disk_operations;
} nodework_demand;

typedef struct nodework_seen {
    nodework_key key;
    int32_t code;
    uint32_t cpu_ms;
    uint32_t peak_kib;
    uint8_t phase;
    uint8_t cause;
    uint8_t reserved[2];
    uint8_t spec_digest[NODEWORK_DIGEST_BYTES];
    uint8_t result_digest[NODEWORK_DIGEST_BYTES];
} nodework_seen;

typedef struct nodework_report {
    uint64_t boot;
    uint64_t starts;
    uint64_t number;
    nodework_demand size;
    uint16_t node;
    uint8_t no_new_work;
    uint8_t count;
    uint8_t reserved[4];
} nodework_report;

typedef struct nodework_want {
    nodework_key key;
    uint64_t job;
    nodework_demand demand;
    uint32_t wall_limit_ms;
    uint16_t node;
    uint8_t verb;
    uint8_t reserved;
    uint8_t spec_digest[NODEWORK_DIGEST_BYTES];
} nodework_want;

typedef struct nodework_refused {
    nodework_key key;
    uint16_t node;
    uint8_t reason;
    uint8_t reserved[5];
} nodework_refused;

typedef struct nodework_beat {
    uint64_t boot;
    uint64_t starts;
    uint64_t own_ms;
    uint64_t heard_ms;
    uint64_t heard_starts;
    uint16_t node;
    uint8_t reserved[6];
} nodework_beat;

typedef struct nodework_job_wanted {
    uint64_t kind;
    uint64_t forecast;
    nodework_demand demand;
    uint32_t wall_limit_ms;
    uint32_t run_ms;
    uint32_t processor_ms;
    uint8_t work_class;
    uint8_t reserved[3];
    uint8_t spec_digest[NODEWORK_DIGEST_BYTES];
} nodework_job_wanted;

typedef struct nodework_node_changed {
    uint16_t node;
    uint8_t health;
    uint8_t reserved[5];
} nodework_node_changed;

typedef struct nodework_look {
    uint8_t reserved[8];
} nodework_look;

typedef struct nodework_placed {
    uint64_t job;
    uint32_t cluster;
    uint32_t epoch;
    uint16_t node;
    uint8_t reserved[6];
} nodework_placed;

typedef struct nodework_ended {
    nodework_key key;
    uint64_t job;
    int32_t code;
    uint32_t cpu_ms;
    uint32_t peak_kib;
    uint8_t cause;
    uint8_t is_result;
    uint8_t reserved[2];
    uint8_t result_digest[NODEWORK_DIGEST_BYTES];
} nodework_ended;

typedef struct nodework_not_started {
    nodework_key key;
    uint64_t job;
    uint8_t reason;
    uint8_t reserved[7];
} nodework_not_started;

typedef struct nodework_job_dropped {
    uint64_t job;
    uint8_t reason;
    uint8_t reserved[7];
} nodework_job_dropped;

_Static_assert(sizeof(nodework_key) == 16, "nodework_key is 16 bytes");
_Static_assert(sizeof(nodework_demand) == 32, "nodework_demand is 32 bytes");
_Static_assert(sizeof(nodework_seen) == 96, "nodework_seen is 96 bytes");
_Static_assert(sizeof(nodework_report) == 64, "nodework_report is 64 bytes");
_Static_assert(sizeof(nodework_want) == 96, "nodework_want is 96 bytes");
_Static_assert(sizeof(nodework_refused) == 24, "nodework_refused is 24 bytes");
_Static_assert(sizeof(nodework_beat) == 48, "nodework_beat is 48 bytes");
_Static_assert(sizeof(nodework_job_wanted) == 96, "nodework_job_wanted is 96 bytes");
_Static_assert(sizeof(nodework_node_changed) == 8, "nodework_node_changed is 8 bytes");
_Static_assert(sizeof(nodework_look) == 8, "nodework_look is 8 bytes");
_Static_assert(sizeof(nodework_placed) == 24, "nodework_placed is 24 bytes");
_Static_assert(sizeof(nodework_ended) == 72, "nodework_ended is 72 bytes");
_Static_assert(sizeof(nodework_not_started) == 32, "nodework_not_started is 32 bytes");
_Static_assert(sizeof(nodework_job_dropped) == 16, "nodework_job_dropped is 16 bytes");

extern const ev_entry nodework_report_entry;
extern const ev_entry nodework_want_entry;
extern const ev_entry nodework_refused_entry;
extern const ev_entry nodework_beat_entry;
extern const ev_entry nodework_job_wanted_entry;
extern const ev_entry nodework_node_changed_entry;
extern const ev_entry nodework_look_entry;
extern const ev_entry nodework_placed_entry;
extern const ev_entry nodework_ended_entry;
extern const ev_entry nodework_not_started_entry;
extern const ev_entry nodework_job_dropped_entry;
extern const ev_catalog nodework_library;

#endif
