#ifndef SYSTEMS_FACTORY_WORK_RUN_CATALOG_RUN_DISK_EVENTS_H
#define SYSTEMS_FACTORY_WORK_RUN_CATALOG_RUN_DISK_EVENTS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    RUN_DISK_FREE_BYTES = 32,
    RUN_DISK_SIZE_BYTES = 64,
    RUN_DISK_SAME_BYTES = 8,
    RUN_DISK_SEEN_BYTES = 8,
    RUN_DISK_WATCH_BYTES = 8,
    RUN_DISK_FREE_RESERVED = 3,
    RUN_DISK_SIZE_RESERVED = 4,
    RUN_DISK_SAME_RESERVED = 4,
    RUN_DISK_WATCH_RESERVED = 7
};

enum {
    RUN_DISK_PATH_MAX = 64,
    RUN_DISK_NAME_MAX = 48,
    RUN_DISK_ROOT_MAX = 7,
    RUN_DISK_SAME_MAX = 64,
    RUN_DISK_SAME_TAIL_MAX = 512
};

enum {
    RUN_DISK_STATE_WHOLE = 0,
    RUN_DISK_STATE_TIME = 1,
    RUN_DISK_STATE_UNREADABLE = 2,
    RUN_DISK_STATE_DEPTH = 3,
    RUN_DISK_STATE_GONE = 4,
    RUN_DISK_STATE_FOUND = 5
};

enum { RUN_DISK_ENOUGH = 0, RUN_DISK_WARNING = 1, RUN_DISK_BELOW = 2 };

enum {
    RUN_DISK_LABEL_UNKNOWN = 0,
    RUN_DISK_LABEL_GARBAGE = 1,
    RUN_DISK_LABEL_REBUILD = 2,
    RUN_DISK_LABEL_KEEP = 3
};

enum {
    RUN_DISK_WATCH_ON = 1,
    RUN_DISK_WATCH_NO_PROGRAM = 2,
    RUN_DISK_WATCH_WORK_LONG = 3
};

typedef struct run_disk_free {
    uint64_t free;
    uint64_t size;
    uint64_t floor;
    uint16_t path_bytes;
    uint8_t root;
    uint8_t state;
    uint8_t level;
    uint8_t reserved[RUN_DISK_FREE_RESERVED];
} run_disk_free;

typedef struct run_disk_size {
    uint64_t number;
    uint64_t bytes;
    uint64_t rebuild_bytes;
    uint64_t entries;
    int64_t newest_us;
    uint64_t run_id;
    uint32_t took_ms;
    uint16_t name_bytes;
    uint8_t root;
    uint8_t state;
    uint8_t label;
    uint8_t reason;
    uint8_t hidden;
    uint8_t cut;
    uint8_t reserved[RUN_DISK_SIZE_RESERVED];
} run_disk_size;

typedef struct run_disk_same {
    uint32_t records;
    uint8_t reserved[RUN_DISK_SAME_RESERVED];
} run_disk_same;

typedef struct run_disk_seen {
    uint64_t number;
} run_disk_seen;

typedef struct run_disk_watch {
    uint8_t watch;
    uint8_t reserved[RUN_DISK_WATCH_RESERVED];
} run_disk_watch;

_Static_assert(sizeof(run_disk_free) == RUN_DISK_FREE_BYTES, "run.disk.free is 32 bytes");
_Static_assert(offsetof(run_disk_free, free) == 0, "run.disk.free.free at 0");
_Static_assert(offsetof(run_disk_free, size) == 8, "run.disk.free.size at 8");
_Static_assert(offsetof(run_disk_free, floor) == 16, "run.disk.free.floor at 16");
_Static_assert(offsetof(run_disk_free, path_bytes) == 24, "run.disk.free.path_bytes at 24");
_Static_assert(offsetof(run_disk_free, root) == 26, "run.disk.free.root at 26");
_Static_assert(offsetof(run_disk_free, state) == 27, "run.disk.free.state at 27");
_Static_assert(offsetof(run_disk_free, level) == 28, "run.disk.free.level at 28");
_Static_assert(offsetof(run_disk_free, reserved) == 29, "run.disk.free.reserved at 29");

_Static_assert(sizeof(run_disk_size) == RUN_DISK_SIZE_BYTES, "run.disk.size is 64 bytes");
_Static_assert(offsetof(run_disk_size, number) == 0, "run.disk.size.number at 0");
_Static_assert(offsetof(run_disk_size, bytes) == 8, "run.disk.size.bytes at 8");
_Static_assert(offsetof(run_disk_size, rebuild_bytes) == 16, "run.disk.size.rebuild_bytes at 16");
_Static_assert(offsetof(run_disk_size, entries) == 24, "run.disk.size.entries at 24");
_Static_assert(offsetof(run_disk_size, newest_us) == 32, "run.disk.size.newest_us at 32");
_Static_assert(offsetof(run_disk_size, run_id) == 40, "run.disk.size.run_id at 40");
_Static_assert(offsetof(run_disk_size, took_ms) == 48, "run.disk.size.took_ms at 48");
_Static_assert(offsetof(run_disk_size, name_bytes) == 52, "run.disk.size.name_bytes at 52");
_Static_assert(offsetof(run_disk_size, root) == 54, "run.disk.size.root at 54");
_Static_assert(offsetof(run_disk_size, state) == 55, "run.disk.size.state at 55");
_Static_assert(offsetof(run_disk_size, label) == 56, "run.disk.size.label at 56");
_Static_assert(offsetof(run_disk_size, reason) == 57, "run.disk.size.reason at 57");
_Static_assert(offsetof(run_disk_size, hidden) == 58, "run.disk.size.hidden at 58");
_Static_assert(offsetof(run_disk_size, cut) == 59, "run.disk.size.cut at 59");
_Static_assert(offsetof(run_disk_size, reserved) == 60, "run.disk.size.reserved at 60");

_Static_assert(sizeof(run_disk_same) == RUN_DISK_SAME_BYTES, "run.disk.same is 8 bytes");
_Static_assert(offsetof(run_disk_same, records) == 0, "run.disk.same.records at 0");
_Static_assert(offsetof(run_disk_same, reserved) == 4, "run.disk.same.reserved at 4");
_Static_assert(sizeof(run_disk_seen) == RUN_DISK_SEEN_BYTES, "run.disk.seen is 8 bytes");
_Static_assert(offsetof(run_disk_seen, number) == 0, "run.disk.seen.number at 0");
_Static_assert(sizeof(run_disk_watch) == RUN_DISK_WATCH_BYTES, "run.disk.watch is 8 bytes");
_Static_assert(offsetof(run_disk_watch, watch) == 0, "run.disk.watch.watch at 0");
_Static_assert(offsetof(run_disk_watch, reserved) == 1, "run.disk.watch.reserved at 1");
_Static_assert(RUN_DISK_SAME_MAX * sizeof(run_disk_seen) == RUN_DISK_SAME_TAIL_MAX, "same tail is at most 512 bytes");

extern const ev_entry run_disk_free_entry;
extern const ev_entry run_disk_size_entry;
extern const ev_entry run_disk_same_entry;
extern const ev_entry run_disk_watch_entry;

#endif
