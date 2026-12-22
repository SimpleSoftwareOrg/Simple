#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/catalog/run_catalog.h"

static const ev_field run_patch_ready_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_patch_ready, run_id), .count = 1},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(run_patch_ready, bytes), .count = 1},
    {.name = "added", .scalar = EV_U32, .offset = offsetof(run_patch_ready, added), .count = 1},
    {.name = "removed", .scalar = EV_U32, .offset = offsetof(run_patch_ready, removed), .count = 1},
    {.name = "files", .scalar = EV_U16, .offset = offsetof(run_patch_ready, files), .count = 1},
    {.name = "verdict", .scalar = EV_U8, .offset = offsetof(run_patch_ready, verdict), .count = 1, .bounded = true,
     .low = RUN_PATCH_GOOD, .high = RUN_PATCH_BAD_MODE},
    {.name = "has_report", .scalar = EV_U8, .offset = offsetof(run_patch_ready, has_report), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "patch", .scalar = EV_U8, .offset = offsetof(run_patch_ready, patch), .count = RUN_RESULT_HASH_BYTES},
    {.name = "report", .scalar = EV_U8, .offset = offsetof(run_patch_ready, report), .count = RUN_RESULT_HASH_BYTES},
    {.name = "rows_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(run_patch_ready, rows_bytes),
     .count = 1, .bounded = true, .low = 0, .high = RUN_PATCH_ROWS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_patch_ready, reserved),
     .count = RUN_PATCH_READY_RESERVED},
};

static const ev_field run_patch_failed_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_patch_failed, run_id), .count = 1},
    {.name = "step", .scalar = EV_U8, .offset = offsetof(run_patch_failed, step), .count = 1, .bounded = true,
     .low = 0, .high = RUN_PATCH_LAST_STEP},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(run_patch_failed, reason), .count = 1, .bounded = true,
     .low = RUN_WHY_BAD, .high = RUN_PATCH_WHY_UNCHECKED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_patch_failed, reserved),
     .count = RUN_PATCH_FAILED_RESERVED},
};

static const ev_field run_publish_wanted_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_publish_wanted, run_id), .count = 1},
    {.name = "issue", .scalar = EV_U32, .offset = offsetof(run_publish_wanted, issue), .count = 1, .bounded = true,
     .low = 1, .high = UINT32_MAX},
    {.name = "patch_bytes", .scalar = EV_U32, .offset = offsetof(run_publish_wanted, patch_bytes), .count = 1},
    {.name = "patch", .scalar = EV_U8, .offset = offsetof(run_publish_wanted, patch), .count = RUN_RESULT_HASH_BYTES},
    {.name = "report", .scalar = EV_U8, .offset = offsetof(run_publish_wanted, report),
     .count = RUN_RESULT_HASH_BYTES},
    {.name = "base", .scalar = EV_CHAR, .offset = offsetof(run_publish_wanted, base), .count = RUN_RESULT_HEX},
    {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(run_publish_wanted, title_bytes), .count = 1, .bounded = true, .low = 0,
     .high = RUN_PUBLISH_TITLE_MAX},
    {.name = "has_report", .scalar = EV_U8, .offset = offsetof(run_publish_wanted, has_report), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_publish_wanted, reserved),
     .count = RUN_PUBLISH_WANTED_RESERVED},
};

static const ev_field run_published_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_published, run_id), .count = 1},
    {.name = "issue", .scalar = EV_U32, .offset = offsetof(run_published, issue), .count = 1, .bounded = true,
     .low = 1, .high = UINT32_MAX},
    {.name = "pull", .scalar = EV_U32, .offset = offsetof(run_published, pull), .count = 1, .bounded = true, .low = 1,
     .high = UINT32_MAX},
    {.name = "head", .scalar = EV_CHAR, .offset = offsetof(run_published, head), .count = RUN_RESULT_HEX},
};

static const ev_field run_publish_failed_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_publish_failed, run_id), .count = 1},
    {.name = "step", .scalar = EV_U8, .offset = offsetof(run_publish_failed, step), .count = 1, .bounded = true,
     .low = 0, .high = RUN_PUBLISH_LAST_STEP},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(run_publish_failed, reason), .count = 1, .bounded = true,
     .low = RUN_WHY_BAD, .high = RUN_WHY_UNCHECKED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_publish_failed, reserved),
     .count = RUN_PUBLISH_FAILED_RESERVED},
};

static const ev_field run_pull_seen_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_pull_seen, run_id), .count = 1},
    {.name = "pull", .scalar = EV_U32, .offset = offsetof(run_pull_seen, pull), .count = 1, .bounded = true, .low = 1,
     .high = UINT32_MAX},
    {.name = "total", .scalar = EV_U16, .offset = offsetof(run_pull_seen, total), .count = 1},
    {.name = "passed", .scalar = EV_U16, .offset = offsetof(run_pull_seen, passed), .count = 1},
    {.name = "failed", .scalar = EV_U16, .offset = offsetof(run_pull_seen, failed), .count = 1},
    {.name = "pending", .scalar = EV_U16, .offset = offsetof(run_pull_seen, pending), .count = 1},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(run_pull_seen, state), .count = 1, .bounded = true,
     .low = RUN_PULL_OPEN, .high = RUN_PULL_CLOSED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_pull_seen, reserved),
     .count = RUN_PULL_SEEN_RESERVED},
};

static const ev_field run_pull_merge_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_pull_merge, run_id), .count = 1},
    {.name = "pull", .scalar = EV_U32, .offset = offsetof(run_pull_merge, pull), .count = 1, .bounded = true, .low = 1,
     .high = UINT32_MAX},
    {.name = "merge", .scalar = EV_U8, .offset = offsetof(run_pull_merge, merge), .count = 1, .bounded = true,
     .low = RUN_MERGE_CLEAR, .high = RUN_MERGE_UNKNOWN},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_pull_merge, reserved),
     .count = RUN_PULL_MERGE_RESERVED},
};

static const ev_field run_report_read_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_report_read, run_id), .count = 1},
    {.name = "met", .scalar = EV_U8, .offset = offsetof(run_report_read, met), .count = 1},
    {.name = "not_met", .scalar = EV_U8, .offset = offsetof(run_report_read, not_met), .count = 1},
    {.name = "not_checked", .scalar = EV_U8, .offset = offsetof(run_report_read, not_checked), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_report_read, reserved),
     .count = RUN_REPORT_READ_RESERVED},
};

static const ev_field run_patch_check_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_patch_check, run_id), .count = 1},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(run_patch_check, bytes), .count = 1},
    {.name = "has_report", .scalar = EV_U8, .offset = offsetof(run_patch_check, has_report), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_patch_check, reserved),
     .count = RUN_PATCH_CHECK_RESERVED},
    {.name = "patch", .scalar = EV_U8, .offset = offsetof(run_patch_check, patch), .count = RUN_RESULT_HASH_BYTES},
    {.name = "report", .scalar = EV_U8, .offset = offsetof(run_patch_check, report), .count = RUN_RESULT_HASH_BYTES},
};

static const ev_field run_publish_found_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_publish_found, run_id), .count = 1},
    {.name = "pull", .scalar = EV_U32, .offset = offsetof(run_publish_found, pull), .count = 1},
    {.name = "step", .scalar = EV_U8, .offset = offsetof(run_publish_found, step), .count = 1, .bounded = true,
     .low = 0, .high = RUN_PUBLISH_LAST_STEP},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_publish_found, reserved),
     .count = RUN_PUBLISH_FOUND_RESERVED},
    {.name = "head", .scalar = EV_CHAR, .offset = offsetof(run_publish_found, head), .count = RUN_RESULT_HEX},
};

const ev_entry run_patch_ready_entry = {
    .name = "run.patch.ready", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_patch_ready),
    .fields = run_patch_ready_fields,
    .field_count = sizeof run_patch_ready_fields / sizeof run_patch_ready_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = RUN_PATCH_ROWS_MAX};

const ev_entry run_patch_failed_entry = {
    .name = "run.patch.failed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_patch_failed),
    .fields = run_patch_failed_fields,
    .field_count = sizeof run_patch_failed_fields / sizeof run_patch_failed_fields[0]};

const ev_entry run_publish_wanted_entry = {
    .name = "run.publish.wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_publish_wanted),
    .fields = run_publish_wanted_fields,
    .field_count = sizeof run_publish_wanted_fields / sizeof run_publish_wanted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = RUN_PUBLISH_TITLE_MAX};

const ev_entry run_published_entry = {
    .name = "run.published", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_published),
    .fields = run_published_fields,
    .field_count = sizeof run_published_fields / sizeof run_published_fields[0]};

const ev_entry run_publish_failed_entry = {
    .name = "run.publish.failed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_publish_failed),
    .fields = run_publish_failed_fields,
    .field_count = sizeof run_publish_failed_fields / sizeof run_publish_failed_fields[0]};

const ev_entry run_pull_seen_entry = {
    .name = "run.pull.seen", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_pull_seen),
    .fields = run_pull_seen_fields,
    .field_count = sizeof run_pull_seen_fields / sizeof run_pull_seen_fields[0]};

const ev_entry run_pull_merge_entry = {
    .name = "run.pull.merge", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_pull_merge),
    .fields = run_pull_merge_fields,
    .field_count = sizeof run_pull_merge_fields / sizeof run_pull_merge_fields[0]};

const ev_entry run_report_read_entry = {
    .name = "run.report.read", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_report_read),
    .fields = run_report_read_fields,
    .field_count = sizeof run_report_read_fields / sizeof run_report_read_fields[0]};

const ev_entry run_patch_check_entry = {
    .name = "run.patch.check", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_patch_check),
    .fields = run_patch_check_fields,
    .field_count = sizeof run_patch_check_fields / sizeof run_patch_check_fields[0]};

const ev_entry run_publish_found_entry = {
    .name = "run.publish.found", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_publish_found),
    .fields = run_publish_found_fields,
    .field_count = sizeof run_publish_found_fields / sizeof run_publish_found_fields[0]};
