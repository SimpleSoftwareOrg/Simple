#include "systems/factory_work/run/catalog/run_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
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

static const ev_field run_output_wanted_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_output_wanted, run_id), .count = 1},
    {.name = "first", .scalar = EV_U64, .offset = offsetof(run_output_wanted, first), .count = 1},
    {.name = "count", .scalar = EV_U32, .offset = offsetof(run_output_wanted, count), .count = 1,
     .bounded = true, .low = 1, .high = RUN_OUTPUT_LINES_MAX},
    {.name = "stream", .scalar = EV_U8, .offset = offsetof(run_output_wanted, stream), .count = 1,
     .bounded = true, .low = PROC_STREAM_STDOUT, .high = PROC_STREAM_STDERR},
    {.name = "from_end", .scalar = EV_U8, .offset = offsetof(run_output_wanted, from_end), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_output_wanted, reserved), .count = 2},
};

static const ev_field run_output_window_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_output_window, run_id), .count = 1},
    {.name = "first", .scalar = EV_U64, .offset = offsetof(run_output_window, first), .count = 1},
    {.name = "total", .scalar = EV_U64, .offset = offsetof(run_output_window, total), .count = 1},
    {.name = "kept_from", .scalar = EV_U64, .offset = offsetof(run_output_window, kept_from), .count = 1},
    {.name = "count", .scalar = EV_U32, .offset = offsetof(run_output_window, count), .count = 1,
     .bounded = true, .low = 0, .high = RUN_OUTPUT_LINES_MAX},
    {.name = "text_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(run_output_window, text_bytes),
     .count = 1, .bounded = true, .low = 0, .high = RUN_OUTPUT_TEXT_MAX},
    {.name = "stream", .scalar = EV_U8, .offset = offsetof(run_output_window, stream), .count = 1,
     .bounded = true, .low = PROC_STREAM_STDOUT, .high = PROC_STREAM_STDERR},
    {.name = "status", .scalar = EV_U8, .offset = offsetof(run_output_window, status), .count = 1,
     .bounded = true, .low = RUN_OUTPUT_WHOLE, .high = RUN_OUTPUT_MISSING},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_output_window, reserved), .count = 6},
};

static const ev_field run_output_indexed_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_output_indexed, run_id), .count = 1},
    {.name = "index", .scalar = EV_U32, .offset = offsetof(run_output_indexed, index), .count = 1},
    {.name = "lines", .scalar = EV_U32, .offset = offsetof(run_output_indexed, lines), .count = 1},
    {.name = "stream", .scalar = EV_U8, .offset = offsetof(run_output_indexed, stream), .count = 1,
     .bounded = true, .low = PROC_STREAM_STDOUT, .high = PROC_STREAM_STDERR},
    {.name = "open", .scalar = EV_U8, .offset = offsetof(run_output_indexed, open), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "missing", .scalar = EV_U8, .offset = offsetof(run_output_indexed, missing), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_output_indexed, reserved), .count = 5},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(run_output_indexed, hash), .count = RUN_OUTPUT_HASH_BYTES},
};

static const ev_field run_output_dropped_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_output_dropped, run_id), .count = 1},
    {.name = "lines", .scalar = EV_U64, .offset = offsetof(run_output_dropped, lines), .count = 1},
    {.name = "chunks", .scalar = EV_U32, .offset = offsetof(run_output_dropped, chunks), .count = 1},
    {.name = "stream", .scalar = EV_U8, .offset = offsetof(run_output_dropped, stream), .count = 1,
     .bounded = true, .low = 0, .high = PROC_STREAM_STDERR},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(run_output_dropped, reason), .count = 1,
     .bounded = true, .low = RUN_OUTPUT_DROP_RUN, .high = RUN_OUTPUT_DROP_CHUNK},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_output_dropped, reserved), .count = 2},
};

static const ev_field run_output_read_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_output_read, run_id), .count = 1},
    {.name = "first", .scalar = EV_U64, .offset = offsetof(run_output_read, first), .count = 1},
    {.name = "count", .scalar = EV_U32, .offset = offsetof(run_output_read, count), .count = 1,
     .bounded = true, .low = 1, .high = RUN_OUTPUT_LINES_MAX},
    {.name = "stream", .scalar = EV_U8, .offset = offsetof(run_output_read, stream), .count = 1,
     .bounded = true, .low = PROC_STREAM_STDOUT, .high = PROC_STREAM_STDERR},
    {.name = "from_end", .scalar = EV_U8, .offset = offsetof(run_output_read, from_end), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_output_read, reserved), .count = 2},
    {.name = "hashes", .scalar = EV_U8, .offset = offsetof(run_output_read, hashes), .count = RUN_OUTPUT_READ_HASH_BYTES},
};

const ev_entry run_output_wanted_entry = {
    .name = "run.output.wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_output_wanted),
    .fields = run_output_wanted_fields, .field_count = sizeof run_output_wanted_fields / sizeof run_output_wanted_fields[0]};

const ev_entry run_output_window_entry = {
    .name = "run.output.window", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_output_window),
    .fields = run_output_window_fields, .field_count = sizeof run_output_window_fields / sizeof run_output_window_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = RUN_OUTPUT_TEXT_MAX};

const ev_entry run_output_indexed_entry = {
    .name = "run.output.indexed", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_output_indexed),
    .fields = run_output_indexed_fields,
    .field_count = sizeof run_output_indexed_fields / sizeof run_output_indexed_fields[0]};

const ev_entry run_output_dropped_entry = {
    .name = "run.output.dropped", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_output_dropped),
    .fields = run_output_dropped_fields,
    .field_count = sizeof run_output_dropped_fields / sizeof run_output_dropped_fields[0]};

const ev_entry run_output_read_entry = {
    .name = "run.output.read", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_output_read),
    .fields = run_output_read_fields, .field_count = sizeof run_output_read_fields / sizeof run_output_read_fields[0]};

static const ev_field run_screen_pressed_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(run_screen_pressed, conn), .count = 1},
    {.name = "button", .scalar = EV_U8, .offset = offsetof(run_screen_pressed, button), .count = 1,
     .bounded = true, .low = RUN_BUTTON_START, .high = RUN_BUTTON_STOP},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_screen_pressed, reserved),
     .count = RUN_SCREEN_PRESSED_RESERVED},
};

const ev_entry run_screen_pressed_entry = {
    .name = "run.screen.pressed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_screen_pressed),
    .fields = run_screen_pressed_fields,
    .field_count = sizeof run_screen_pressed_fields / sizeof run_screen_pressed_fields[0]};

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
    &run_output_wanted_entry,
    &run_output_window_entry,
    &run_output_indexed_entry,
    &run_output_dropped_entry,
    &run_output_read_entry,
    &run_screen_pressed_entry,
    &io_blob_stored_entry,
    &run_clone_wanted_entry,
    &run_clone_based_entry,
    &run_clone_sized_entry,
    &run_clone_failed_entry,
    &run_agent_read_entry,
    &run_agent_step_entry,
    &run_agent_tool_entry,
    &run_agent_usage_entry,
    &run_agent_ended_entry,
    &run_brief_wanted_entry,
    &run_brief_based_entry,
    &run_brief_compose_entry,
    &run_brief_ready_entry,
    &run_brief_failed_entry,
    &io_blob_part_entry,
    &io_blob_close_entry,
    &run_asked_entry,
    &run_answered_entry,
    &run_patch_ready_entry,
    &run_patch_failed_entry,
    &run_publish_wanted_entry,
    &run_published_entry,
    &run_publish_failed_entry,
    &run_pull_seen_entry,
    &run_discard_wanted_entry,
    &run_discarded_entry,
    &run_issues_wanted_entry,
    &run_issues_listed_entry,
    &run_issues_failed_entry,
    &call_asked_entry,
    &call_reply_entry,
    &declare_row_entry,
    &run_patch_check_entry,
    &run_publish_found_entry,
    &run_pull_merge_entry,
    &run_show_asked_entry,
    &run_show_read_entry,
    &run_show_part_entry,
    &run_report_read_entry,
    &run_said_ready_entry,
    &run_said_read_entry,
    &run_brief_titled_entry,
    &run_start_asked_entry,
    &run_limits_set_entry,
    &run_limits_reached_entry,
    &run_limit_entry,
    &run_disk_free_entry,
    &run_disk_size_entry,
    &run_disk_same_entry,
    &run_disk_watch_entry,
    &run_again_asked_entry,
    &run_follows_entry,
    &run_clone_check_entry,
    &run_place_set_entry,
    &run_project_asked_entry,
    &run_project_set_entry,
    &run_read_over_entry,
    &run_patch_guarded_entry,
    &run_guard_check_entry,
    &run_list_asked_entry,
    &run_project_issues_entry,
    &run_list_check_entry,
};

static const ev_catalog *const run_libraries[] = {
    &proc_library,
    &clock_library,
    &io_library,
    &call_library,
    &declare_library,
};

const ev_catalog factory_run_catalog = {
    .name = "factory.run",
    .scope = RUN_SCOPE,
    .entries = run_entries,
    .entry_count = sizeof run_entries / sizeof run_entries[0],
    .libraries = run_libraries,
    .library_count = sizeof run_libraries / sizeof run_libraries[0],
};
