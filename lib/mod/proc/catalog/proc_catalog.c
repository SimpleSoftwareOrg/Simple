#include "lib/mod/proc/catalog/proc_catalog.h"

static const ev_field proc_start_wanted_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(proc_start_wanted, starts), .count = 1},
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(proc_start_wanted, run_id), .count = 1},
    {.name = "corr_id", .scalar = EV_U64, .offset = offsetof(proc_start_wanted, corr_id), .count = 1},
    {.name = "deadline_us", .scalar = EV_I64, .offset = offsetof(proc_start_wanted, deadline_us), .count = 1},
    {.name = "wall_limit_ms", .scalar = EV_U32, .offset = offsetof(proc_start_wanted, wall_limit_ms), .count = 1,
     .bounded = true, .low = 1, .high = PROC_WALL_LIMIT_MAX_MS},
    {.name = "cpu_limit_ms", .scalar = EV_U32, .offset = offsetof(proc_start_wanted, cpu_limit_ms), .count = 1,
     .bounded = true, .low = 0, .high = PROC_WALL_LIMIT_MAX_MS},
    {.name = "mem_limit_bytes", .scalar = EV_U64, .offset = offsetof(proc_start_wanted, mem_limit_bytes), .count = 1},
    {.name = "output_limit_bytes", .scalar = EV_U64, .offset = offsetof(proc_start_wanted, output_limit_bytes),
     .count = 1},
    {.name = "output_limit_chunks", .scalar = EV_U32, .offset = offsetof(proc_start_wanted, output_limit_chunks),
     .count = 1},
    {.name = "arg_count", .scalar = EV_U16, .offset = offsetof(proc_start_wanted, arg_count), .count = 1,
     .bounded = true, .low = 0, .high = PROC_ARG_COUNT_MAX},
    {.name = "program_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(proc_start_wanted, program_bytes),
     .count = 1, .bounded = true, .low = 1, .high = PROC_PROGRAM_BYTES_MAX},
    {.name = "cwd_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(proc_start_wanted, cwd_bytes),
     .count = 1, .bounded = true, .low = 0, .high = PROC_CWD_BYTES_MAX},
    {.name = "cred_ref_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(proc_start_wanted, cred_ref_bytes),
     .count = 1, .bounded = true, .low = 0, .high = PROC_CRED_REF_BYTES_MAX},
    {.name = "args_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(proc_start_wanted, args_bytes),
     .count = 1, .bounded = true, .low = 0, .high = PROC_ARGS_BYTES_MAX},
    {.name = "stream_mask", .scalar = EV_U8, .offset = offsetof(proc_start_wanted, stream_mask), .count = 1,
     .bounded = true, .low = 0, .high = PROC_STREAM_MASK_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(proc_start_wanted, reserved), .count = 7},
};

static const ev_field proc_started_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(proc_started, starts), .count = 1},
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(proc_started, run_id), .count = 1},
    {.name = "request_seq", .scalar = EV_U64, .offset = offsetof(proc_started, request_seq), .count = 1},
};

static const ev_field proc_output_stored_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(proc_output_stored, run_id), .count = 1},
    {.name = "index", .scalar = EV_U32, .offset = offsetof(proc_output_stored, index), .count = 1},
    {.name = "length", .scalar = EV_U32, .offset = offsetof(proc_output_stored, length), .count = 1,
     .bounded = true, .low = 1, .high = PROC_CHUNK_BYTES_MAX},
    {.name = "stream", .scalar = EV_U8, .offset = offsetof(proc_output_stored, stream), .count = 1,
     .bounded = true, .low = PROC_STREAM_STDOUT, .high = PROC_STREAM_STDERR},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(proc_output_stored, reserved), .count = 7},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(proc_output_stored, hash), .count = PROC_HASH_BYTES},
};

static const ev_field proc_exited_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(proc_exited, run_id), .count = 1},
    {.name = "request_seq", .scalar = EV_U64, .offset = offsetof(proc_exited, request_seq), .count = 1},
    {.name = "wall_time_us", .scalar = EV_U64, .offset = offsetof(proc_exited, wall_time_us), .count = 1},
    {.name = "user_time_us", .scalar = EV_U64, .offset = offsetof(proc_exited, user_time_us), .count = 1},
    {.name = "sys_time_us", .scalar = EV_U64, .offset = offsetof(proc_exited, sys_time_us), .count = 1},
    {.name = "max_rss_bytes", .scalar = EV_U64, .offset = offsetof(proc_exited, max_rss_bytes), .count = 1},
    {.name = "stdout_chunks", .scalar = EV_U32, .offset = offsetof(proc_exited, stdout_chunks), .count = 1},
    {.name = "stderr_chunks", .scalar = EV_U32, .offset = offsetof(proc_exited, stderr_chunks), .count = 1},
    {.name = "exit_code", .scalar = EV_I32, .offset = offsetof(proc_exited, exit_code), .count = 1},
    {.name = "signal", .scalar = EV_I32, .offset = offsetof(proc_exited, signal), .count = 1},
    {.name = "term_kind", .scalar = EV_U8, .offset = offsetof(proc_exited, term_kind), .count = 1,
     .bounded = true, .low = PROC_TERM_EXITED, .high = PROC_TERM_SIGNALED},
    {.name = "output_truncated", .scalar = EV_U8, .offset = offsetof(proc_exited, output_truncated), .count = 1,
     .bounded = true, .low = 0, .high = PROC_TRUNCATED_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(proc_exited, reserved), .count = 6},
};

static const ev_field proc_kill_wanted_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(proc_kill_wanted, starts), .count = 1},
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(proc_kill_wanted, run_id), .count = 1},
    {.name = "grace_ms", .scalar = EV_U32, .offset = offsetof(proc_kill_wanted, grace_ms), .count = 1,
     .bounded = true, .low = 0, .high = PROC_GRACE_MAX_MS},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(proc_kill_wanted, reason), .count = 1,
     .bounded = true, .low = PROC_KILL_CANCEL, .high = PROC_KILL_SHUTDOWN},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(proc_kill_wanted, reserved), .count = 3},
};

static const ev_field proc_killed_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(proc_killed, run_id), .count = 1},
    {.name = "request_seq", .scalar = EV_U64, .offset = offsetof(proc_killed, request_seq), .count = 1},
    {.name = "wall_time_us", .scalar = EV_U64, .offset = offsetof(proc_killed, wall_time_us), .count = 1},
    {.name = "stdout_chunks", .scalar = EV_U32, .offset = offsetof(proc_killed, stdout_chunks), .count = 1},
    {.name = "stderr_chunks", .scalar = EV_U32, .offset = offsetof(proc_killed, stderr_chunks), .count = 1},
    {.name = "signal", .scalar = EV_I32, .offset = offsetof(proc_killed, signal), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(proc_killed, reason), .count = 1,
     .bounded = true, .low = PROC_KILL_CANCEL, .high = PROC_KILL_SHUTDOWN},
    {.name = "output_truncated", .scalar = EV_U8, .offset = offsetof(proc_killed, output_truncated), .count = 1,
     .bounded = true, .low = 0, .high = PROC_TRUNCATED_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(proc_killed, reserved), .count = 2},
};

static const ev_field proc_timed_out_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(proc_timed_out, run_id), .count = 1},
    {.name = "request_seq", .scalar = EV_U64, .offset = offsetof(proc_timed_out, request_seq), .count = 1},
    {.name = "wall_time_us", .scalar = EV_U64, .offset = offsetof(proc_timed_out, wall_time_us), .count = 1},
    {.name = "stdout_chunks", .scalar = EV_U32, .offset = offsetof(proc_timed_out, stdout_chunks), .count = 1},
    {.name = "stderr_chunks", .scalar = EV_U32, .offset = offsetof(proc_timed_out, stderr_chunks), .count = 1},
    {.name = "wall_limit_ms", .scalar = EV_U32, .offset = offsetof(proc_timed_out, wall_limit_ms), .count = 1,
     .bounded = true, .low = 1, .high = PROC_WALL_LIMIT_MAX_MS},
    {.name = "signal", .scalar = EV_I32, .offset = offsetof(proc_timed_out, signal), .count = 1},
    {.name = "killed_cleanly", .scalar = EV_U8, .offset = offsetof(proc_timed_out, killed_cleanly), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "output_truncated", .scalar = EV_U8, .offset = offsetof(proc_timed_out, output_truncated), .count = 1,
     .bounded = true, .low = 0, .high = PROC_TRUNCATED_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(proc_timed_out, reserved), .count = 6},
};

static const ev_field proc_unknown_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(proc_unknown, run_id), .count = 1},
    {.name = "request_seq", .scalar = EV_U64, .offset = offsetof(proc_unknown, request_seq), .count = 1},
    {.name = "request_kind", .scalar = EV_U16, .offset = offsetof(proc_unknown, request_kind), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(proc_unknown, reason), .count = 1,
     .bounded = true, .low = PROC_UNKNOWN_AGAIN, .high = PROC_UNKNOWN_WAIT_FAILED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(proc_unknown, reserved), .count = 5},
};

static const ev_field proc_start_refused_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(proc_start_refused, run_id), .count = 1},
    {.name = "request_seq", .scalar = EV_U64, .offset = offsetof(proc_start_refused, request_seq), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(proc_start_refused, reason), .count = 1,
     .bounded = true, .low = PROC_REFUSED_AT_LIMIT, .high = PROC_REFUSED_BAD_ARGS},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(proc_start_refused, reserved), .count = 7},
};

const ev_entry proc_start_wanted_entry = {
    .name = "proc.start_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(proc_start_wanted),
    .fields = proc_start_wanted_fields,
    .field_count = sizeof proc_start_wanted_fields / sizeof proc_start_wanted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PROC_START_TAIL_MAX};

const ev_entry proc_started_entry = {
    .name = "proc.started", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(proc_started),
    .fields = proc_started_fields, .field_count = sizeof proc_started_fields / sizeof proc_started_fields[0]};

const ev_entry proc_output_stored_entry = {
    .name = "proc.output_stored", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(proc_output_stored), .fields = proc_output_stored_fields,
    .field_count = sizeof proc_output_stored_fields / sizeof proc_output_stored_fields[0]};

const ev_entry proc_exited_entry = {
    .name = "proc.exited", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(proc_exited),
    .fields = proc_exited_fields, .field_count = sizeof proc_exited_fields / sizeof proc_exited_fields[0]};

const ev_entry proc_kill_wanted_entry = {
    .name = "proc.kill_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(proc_kill_wanted),
    .fields = proc_kill_wanted_fields, .field_count = sizeof proc_kill_wanted_fields / sizeof proc_kill_wanted_fields[0]};

const ev_entry proc_killed_entry = {
    .name = "proc.killed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(proc_killed),
    .fields = proc_killed_fields, .field_count = sizeof proc_killed_fields / sizeof proc_killed_fields[0]};

const ev_entry proc_timed_out_entry = {
    .name = "proc.timed_out", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(proc_timed_out),
    .fields = proc_timed_out_fields, .field_count = sizeof proc_timed_out_fields / sizeof proc_timed_out_fields[0]};

const ev_entry proc_unknown_entry = {
    .name = "proc.unknown", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(proc_unknown),
    .fields = proc_unknown_fields, .field_count = sizeof proc_unknown_fields / sizeof proc_unknown_fields[0]};

const ev_entry proc_start_refused_entry = {
    .name = "proc.start_refused", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(proc_start_refused), .fields = proc_start_refused_fields,
    .field_count = sizeof proc_start_refused_fields / sizeof proc_start_refused_fields[0]};

static const ev_entry *const proc_entries[] = {
    &proc_start_wanted_entry,
    &proc_started_entry,
    &proc_output_stored_entry,
    &proc_exited_entry,
    &proc_kill_wanted_entry,
    &proc_killed_entry,
    &proc_timed_out_entry,
    &proc_unknown_entry,
    &proc_start_refused_entry,
};

const ev_catalog proc_library = {
    .name = "proc",
    .scope = EV_SCOPE_LIBRARY,
    .entries = proc_entries,
    .entry_count = sizeof proc_entries / sizeof proc_entries[0],
};
