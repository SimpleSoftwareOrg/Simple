#include <stddef.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

static const ev_field run_clone_wanted_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_clone_wanted, run_id), .count = 1},
    {.name = "task_id", .scalar = EV_U64, .offset = offsetof(run_clone_wanted, task_id), .count = 1},
    {.name = "wall_limit_ms", .scalar = EV_U32, .offset = offsetof(run_clone_wanted, wall_limit_ms), .count = 1,
     .bounded = true, .low = 1, .high = PROC_WALL_LIMIT_MAX_MS},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_clone_wanted, reserved),
     .count = RUN_CLONE_WANTED_RESERVED},
    {.name = "base", .scalar = EV_CHAR, .offset = offsetof(run_clone_wanted, base), .count = RUN_CLONE_HEX},
};

static const ev_field run_clone_based_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_clone_based, run_id), .count = 1},
    {.name = "base", .scalar = EV_CHAR, .offset = offsetof(run_clone_based, base), .count = RUN_CLONE_HEX},
};

static const ev_field run_clone_sized_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_clone_sized, run_id), .count = 1},
    {.name = "bytes", .scalar = EV_U64, .offset = offsetof(run_clone_sized, bytes), .count = 1},
};

static const ev_field run_clone_failed_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_clone_failed, run_id), .count = 1},
    {.name = "task_id", .scalar = EV_U64, .offset = offsetof(run_clone_failed, task_id), .count = 1},
    {.name = "step", .scalar = EV_U8, .offset = offsetof(run_clone_failed, step), .count = 1, .bounded = true,
     .low = 0, .high = RUN_CLONE_LAST_STEP},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(run_clone_failed, reason), .count = 1, .bounded = true,
     .low = RUN_CLONE_WHY_BAD, .high = RUN_CLONE_WHY_STOPPED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_clone_failed, reserved),
     .count = RUN_CLONE_FAILED_RESERVED},
};

const ev_entry run_clone_wanted_entry = {
    .name = "run.clone.wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_clone_wanted),
    .fields = run_clone_wanted_fields,
    .field_count = sizeof run_clone_wanted_fields / sizeof run_clone_wanted_fields[0]};

const ev_entry run_clone_based_entry = {
    .name = "run.clone.based", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_clone_based),
    .fields = run_clone_based_fields,
    .field_count = sizeof run_clone_based_fields / sizeof run_clone_based_fields[0]};

const ev_entry run_clone_sized_entry = {
    .name = "run.clone.sized", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_clone_sized),
    .fields = run_clone_sized_fields,
    .field_count = sizeof run_clone_sized_fields / sizeof run_clone_sized_fields[0]};

const ev_entry run_clone_failed_entry = {
    .name = "run.clone.failed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_clone_failed),
    .fields = run_clone_failed_fields,
    .field_count = sizeof run_clone_failed_fields / sizeof run_clone_failed_fields[0]};
