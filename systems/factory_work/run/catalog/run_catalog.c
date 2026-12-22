#include "systems/factory_work/run/catalog/run_catalog.h"

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"

static const ev_field run_wanted_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_wanted, run_id), .count = 1},
    {.name = "task_id", .scalar = EV_U64, .offset = offsetof(run_wanted, task_id), .count = 1},
    {.name = "wall_limit_ms", .scalar = EV_U32, .offset = offsetof(run_wanted, wall_limit_ms), .count = 1,
     .bounded = true, .low = 1, .high = PROC_WALL_LIMIT_MAX_MS},
    {.name = "cpu_limit_ms", .scalar = EV_U32, .offset = offsetof(run_wanted, cpu_limit_ms), .count = 1,
     .bounded = true, .low = 0, .high = PROC_WALL_LIMIT_MAX_MS},
    {.name = "mem_limit_bytes", .scalar = EV_U64, .offset = offsetof(run_wanted, mem_limit_bytes), .count = 1},
    {.name = "output_limit_bytes", .scalar = EV_U64, .offset = offsetof(run_wanted, output_limit_bytes), .count = 1},
    {.name = "output_limit_chunks", .scalar = EV_U32, .offset = offsetof(run_wanted, output_limit_chunks), .count = 1},
    {.name = "arg_count", .scalar = EV_U16, .offset = offsetof(run_wanted, arg_count), .count = 1,
     .bounded = true, .low = 0, .high = PROC_ARG_COUNT_MAX},
    {.name = "program_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(run_wanted, program_bytes),
     .count = 1, .bounded = true, .low = 1, .high = PROC_PROGRAM_BYTES_MAX},
    {.name = "cwd_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(run_wanted, cwd_bytes),
     .count = 1, .bounded = true, .low = 0, .high = PROC_CWD_BYTES_MAX},
    {.name = "cred_ref_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(run_wanted, cred_ref_bytes),
     .count = 1, .bounded = true, .low = 0, .high = PROC_CRED_REF_BYTES_MAX},
    {.name = "args_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(run_wanted, args_bytes),
     .count = 1, .bounded = true, .low = 0, .high = PROC_ARGS_BYTES_MAX},
    {.name = "stream_mask", .scalar = EV_U8, .offset = offsetof(run_wanted, stream_mask), .count = 1,
     .bounded = true, .low = 0, .high = PROC_STREAM_MASK_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_wanted, reserved), .count = 7},
};

static const ev_field run_refused_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_refused, run_id), .count = 1},
    {.name = "task_id", .scalar = EV_U64, .offset = offsetof(run_refused, task_id), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(run_refused, reason), .count = 1,
     .bounded = true, .low = RUN_REFUSED_AT_CAPACITY, .high = RUN_REFUSED_DUPLICATE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_refused, reserved), .count = 7},
};

static const ev_field run_lost_fields[] = {
    {.name = "task_id", .scalar = EV_U64, .offset = offsetof(run_lost, task_id), .count = 1},
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_lost, run_id), .count = 1},
    {.name = "request_seq", .scalar = EV_U64, .offset = offsetof(run_lost, request_seq), .count = 1},
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(run_lost, starts), .count = 1},
    {.name = "request_kind", .scalar = EV_U16, .offset = offsetof(run_lost, request_kind), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(run_lost, reason), .count = 1,
     .bounded = true, .low = RUN_LOST_RESTARTED, .high = RUN_LOST_DEADLINE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_lost, reserved), .count = 5},
};

static const ev_field run_container_wanted_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_container_wanted, run_id), .count = 1},
    {.name = "task_id", .scalar = EV_U64, .offset = offsetof(run_container_wanted, task_id), .count = 1},
    {.name = "wall_limit_ms", .scalar = EV_U32, .offset = offsetof(run_container_wanted, wall_limit_ms), .count = 1,
     .bounded = true, .low = 1, .high = PROC_WALL_LIMIT_MAX_MS},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_container_wanted, reserved),
     .count = 4},
};

static const ev_field run_container_stop_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_container_stop, run_id), .count = 1},
};

const ev_entry run_container_wanted_entry = {
    .name = "run.container.wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(run_container_wanted), .fields = run_container_wanted_fields,
    .field_count = sizeof run_container_wanted_fields / sizeof run_container_wanted_fields[0]};

const ev_entry run_container_stop_entry = {
    .name = "run.container.stop", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(run_container_stop), .fields = run_container_stop_fields,
    .field_count = sizeof run_container_stop_fields / sizeof run_container_stop_fields[0]};

const ev_entry run_wanted_entry = {
    .name = "run.wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_wanted),
    .fields = run_wanted_fields, .field_count = sizeof run_wanted_fields / sizeof run_wanted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PROC_START_TAIL_MAX};

const ev_entry run_refused_entry = {
    .name = "run.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_refused),
    .fields = run_refused_fields, .field_count = sizeof run_refused_fields / sizeof run_refused_fields[0]};

const ev_entry run_lost_entry = {
    .name = "run.lost", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_lost),
    .fields = run_lost_fields, .field_count = sizeof run_lost_fields / sizeof run_lost_fields[0]};

static const ev_entry *const run_entries[] = {
    &run_wanted_entry,
    &run_refused_entry,
    &run_lost_entry,
    &proc_start_wanted_entry,
    &proc_started_entry,
    &proc_output_stored_entry,
    &proc_exited_entry,
    &proc_kill_wanted_entry,
    &proc_killed_entry,
    &proc_timed_out_entry,
    &proc_unknown_entry,
    &proc_start_refused_entry,
    &clock_tick_entry,
    &clock_wake_entry,
    &run_container_wanted_entry,
    &run_container_stop_entry,
};

static const ev_catalog *const run_libraries[] = {
    &proc_library,
    &clock_library,
};

const ev_catalog factory_run_catalog = {
    .name = "factory.run",
    .scope = RUN_SCOPE,
    .entries = run_entries,
    .entry_count = sizeof run_entries / sizeof run_entries[0],
    .libraries = run_libraries,
    .library_count = sizeof run_libraries / sizeof run_libraries[0],
};
