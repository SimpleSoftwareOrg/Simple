#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/catalog/run_catalog.h"

static const ev_field run_disk_seen_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(run_disk_seen, number), .count = 1},
};

static const ev_field run_disk_free_fields[] = {
    {.name = "free", .scalar = EV_U64, .offset = offsetof(run_disk_free, free), .count = 1},
    {.name = "size", .scalar = EV_U64, .offset = offsetof(run_disk_free, size), .count = 1},
    {.name = "floor", .scalar = EV_U64, .offset = offsetof(run_disk_free, floor), .count = 1},
    {.name = "path_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(run_disk_free, path_bytes),
     .count = 1, .bounded = true, .low = 1, .high = RUN_DISK_PATH_MAX},
    {.name = "root", .scalar = EV_U8, .offset = offsetof(run_disk_free, root), .count = 1, .bounded = true, .low = 0,
     .high = RUN_DISK_ROOT_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(run_disk_free, state), .count = 1, .bounded = true,
     .low = RUN_DISK_STATE_WHOLE, .high = RUN_DISK_STATE_GONE},
    {.name = "level", .scalar = EV_U8, .offset = offsetof(run_disk_free, level), .count = 1, .bounded = true,
     .low = RUN_DISK_ENOUGH, .high = RUN_DISK_BELOW},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_disk_free, reserved),
     .count = RUN_DISK_FREE_RESERVED},
};

static const ev_field run_disk_size_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(run_disk_size, number), .count = 1},
    {.name = "bytes", .scalar = EV_U64, .offset = offsetof(run_disk_size, bytes), .count = 1},
    {.name = "rebuild_bytes", .scalar = EV_U64, .offset = offsetof(run_disk_size, rebuild_bytes), .count = 1},
    {.name = "entries", .scalar = EV_U64, .offset = offsetof(run_disk_size, entries), .count = 1},
    {.name = "newest_us", .scalar = EV_I64, .offset = offsetof(run_disk_size, newest_us), .count = 1},
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_disk_size, run_id), .count = 1},
    {.name = "took_ms", .scalar = EV_U32, .offset = offsetof(run_disk_size, took_ms), .count = 1},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(run_disk_size, name_bytes),
     .count = 1, .bounded = true, .low = 0, .high = RUN_DISK_NAME_MAX},
    {.name = "root", .scalar = EV_U8, .offset = offsetof(run_disk_size, root), .count = 1, .bounded = true, .low = 0,
     .high = RUN_DISK_ROOT_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(run_disk_size, state), .count = 1, .bounded = true,
     .low = RUN_DISK_STATE_WHOLE, .high = RUN_DISK_STATE_FOUND},
    {.name = "label", .scalar = EV_U8, .offset = offsetof(run_disk_size, label), .count = 1, .bounded = true,
     .low = RUN_DISK_LABEL_UNKNOWN, .high = RUN_DISK_LABEL_KEEP},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(run_disk_size, reason), .count = 1},
    {.name = "hidden", .scalar = EV_U8, .offset = offsetof(run_disk_size, hidden), .count = 1, .bounded = true,
     .low = 0, .high = 1},
    {.name = "cut", .scalar = EV_U8, .offset = offsetof(run_disk_size, cut), .count = 1, .bounded = true, .low = 0,
     .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_disk_size, reserved),
     .count = RUN_DISK_SIZE_RESERVED},
};

static const ev_field run_disk_same_fields[] = {
    {.name = "records", .scalar = EV_U32, .role = EV_TAIL_COUNT, .offset = offsetof(run_disk_same, records), .count = 1,
     .bounded = true, .low = 1, .high = RUN_DISK_SAME_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_disk_same, reserved),
     .count = RUN_DISK_SAME_RESERVED},
};

static const ev_field run_disk_watch_fields[] = {
    {.name = "watch", .scalar = EV_U8, .offset = offsetof(run_disk_watch, watch), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_disk_watch, reserved),
     .count = RUN_DISK_WATCH_RESERVED},
};

const ev_entry run_disk_free_entry = {
    .name = "run.disk.free", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_disk_free),
    .fields = run_disk_free_fields, .field_count = sizeof run_disk_free_fields / sizeof run_disk_free_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = RUN_DISK_PATH_MAX};

const ev_entry run_disk_size_entry = {
    .name = "run.disk.size", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_disk_size),
    .fields = run_disk_size_fields, .field_count = sizeof run_disk_size_fields / sizeof run_disk_size_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = RUN_DISK_NAME_MAX};

const ev_entry run_disk_same_entry = {
    .name = "run.disk.same", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_disk_same),
    .fields = run_disk_same_fields, .field_count = sizeof run_disk_same_fields / sizeof run_disk_same_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = RUN_DISK_SAME_TAIL_MAX, .tail_record_bytes = sizeof(run_disk_seen),
    .tail_fields = run_disk_seen_fields, .tail_field_count = sizeof run_disk_seen_fields / sizeof run_disk_seen_fields[0]};

const ev_entry run_disk_watch_entry = {
    .name = "run.disk.watch", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_disk_watch),
    .fields = run_disk_watch_fields, .field_count = sizeof run_disk_watch_fields / sizeof run_disk_watch_fields[0]};
