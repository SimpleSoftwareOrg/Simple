#include <stddef.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

static const ev_field run_brief_wanted_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_brief_wanted, run_id), .count = 1},
    {.name = "task_id", .scalar = EV_U64, .offset = offsetof(run_brief_wanted, task_id), .count = 1},
    {.name = "wall_limit_ms", .scalar = EV_U32, .offset = offsetof(run_brief_wanted, wall_limit_ms), .count = 1,
     .bounded = true, .low = 1, .high = PROC_WALL_LIMIT_MAX_MS},
    {.name = "issue", .scalar = EV_U32, .offset = offsetof(run_brief_wanted, issue), .count = 1, .bounded = true,
     .low = 1, .high = UINT32_MAX},
};

static const ev_field run_brief_based_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_brief_based, run_id), .count = 1},
    {.name = "base", .scalar = EV_CHAR, .offset = offsetof(run_brief_based, base), .count = RUN_BRIEF_HEX},
};

static const ev_field run_brief_compose_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_brief_compose, run_id), .count = 1},
    {.name = "issue", .scalar = EV_U32, .offset = offsetof(run_brief_compose, issue), .count = 1, .bounded = true,
     .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_brief_compose, reserved),
     .count = RUN_BRIEF_COMPOSE_RESERVED},
    {.name = "card", .scalar = EV_U8, .offset = offsetof(run_brief_compose, card), .count = RUN_BRIEF_HASH_BYTES},
    {.name = "rules", .scalar = EV_U8, .offset = offsetof(run_brief_compose, rules), .count = RUN_BRIEF_HASH_BYTES},
    {.name = "base", .scalar = EV_CHAR, .offset = offsetof(run_brief_compose, base), .count = RUN_BRIEF_HEX},
};

static const ev_field run_brief_ready_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_brief_ready, run_id), .count = 1},
    {.name = "task_id", .scalar = EV_U64, .offset = offsetof(run_brief_ready, task_id), .count = 1},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(run_brief_ready, bytes), .count = 1, .bounded = true,
     .low = 1, .high = RUN_BRIEF_TEXT_MAX},
    {.name = "issue", .scalar = EV_U32, .offset = offsetof(run_brief_ready, issue), .count = 1, .bounded = true,
     .low = 1, .high = UINT32_MAX},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(run_brief_ready, hash), .count = RUN_BRIEF_HASH_BYTES},
    {.name = "base", .scalar = EV_CHAR, .offset = offsetof(run_brief_ready, base), .count = RUN_BRIEF_HEX},
};

static const ev_field run_brief_failed_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_brief_failed, run_id), .count = 1},
    {.name = "task_id", .scalar = EV_U64, .offset = offsetof(run_brief_failed, task_id), .count = 1},
    {.name = "step", .scalar = EV_U8, .offset = offsetof(run_brief_failed, step), .count = 1, .bounded = true,
     .low = 0, .high = RUN_BRIEF_LAST_STEP},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(run_brief_failed, reason), .count = 1, .bounded = true,
     .low = RUN_BRIEF_WHY_BAD, .high = RUN_BRIEF_WHY_UNCHECKED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_brief_failed, reserved),
     .count = RUN_BRIEF_FAILED_RESERVED},
};

static const ev_field run_brief_titled_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_brief_titled, run_id), .count = 1},
    {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(run_brief_titled, title_bytes),
     .count = 1, .bounded = true, .low = 1, .high = RUN_BRIEF_TITLE_KEPT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_brief_titled, reserved),
     .count = RUN_BRIEF_TITLED_RESERVED},
};

const ev_entry run_brief_wanted_entry = {
    .name = "run.brief.wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_brief_wanted),
    .fields = run_brief_wanted_fields,
    .field_count = sizeof run_brief_wanted_fields / sizeof run_brief_wanted_fields[0]};

const ev_entry run_brief_based_entry = {
    .name = "run.brief.based", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_brief_based),
    .fields = run_brief_based_fields,
    .field_count = sizeof run_brief_based_fields / sizeof run_brief_based_fields[0]};

const ev_entry run_brief_compose_entry = {
    .name = "run.brief.compose", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_brief_compose),
    .fields = run_brief_compose_fields,
    .field_count = sizeof run_brief_compose_fields / sizeof run_brief_compose_fields[0]};

const ev_entry run_brief_ready_entry = {
    .name = "run.brief.ready", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_brief_ready),
    .fields = run_brief_ready_fields,
    .field_count = sizeof run_brief_ready_fields / sizeof run_brief_ready_fields[0]};

const ev_entry run_brief_failed_entry = {
    .name = "run.brief.failed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_brief_failed),
    .fields = run_brief_failed_fields,
    .field_count = sizeof run_brief_failed_fields / sizeof run_brief_failed_fields[0]};

const ev_entry run_brief_titled_entry = {
    .name = "run.brief.titled", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_brief_titled),
    .fields = run_brief_titled_fields,
    .field_count = sizeof run_brief_titled_fields / sizeof run_brief_titled_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = RUN_BRIEF_TITLE_KEPT};
