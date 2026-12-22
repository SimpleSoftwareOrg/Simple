#include "systems/factory_work/task/catalog/task_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"

static const ev_field task_asked_fields[] = {
    {.name = "parent_task_id", .scalar = EV_U64, .offset = offsetof(task_asked, parent_task_id), .count = 1},
    {.name = "caller_id", .scalar = EV_U64, .offset = offsetof(task_asked, caller_id), .count = 1},
    {.name = "spec_hash", .scalar = EV_U8, .offset = offsetof(task_asked, spec_hash), .count = TASK_HASH_BYTES},
    {.name = "spec_bytes", .scalar = EV_U64, .offset = offsetof(task_asked, spec_bytes), .count = 1},
    {.name = "issue_ref_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(task_asked, issue_ref_bytes),
     .count = 1, .bounded = true, .low = 0, .high = TASK_ISSUE_REF_MAX},
    {.name = "repo_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(task_asked, repo_bytes),
     .count = 1, .bounded = true, .low = 1, .high = TASK_REPO_MAX},
    {.name = "branch_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(task_asked, branch_bytes),
     .count = 1, .bounded = true, .low = 1, .high = TASK_BRANCH_MAX},
    {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(task_asked, title_bytes),
     .count = 1, .bounded = true, .low = 1, .high = TASK_TITLE_MAX},
    {.name = "priority", .scalar = EV_U8, .offset = offsetof(task_asked, priority), .count = 1,
     .bounded = true, .low = TASK_PRIORITY_LOW, .high = TASK_PRIORITY_URGENT},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(task_asked, source), .count = 1,
     .bounded = true, .low = TASK_SOURCE_ISSUE, .high = TASK_SOURCE_INTERNAL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(task_asked, reserved),
     .count = TASK_ASKED_RESERVED},
};

static const ev_field task_created_fields[] = {
    {.name = "task_id", .scalar = EV_U64, .offset = offsetof(task_created, task_id), .count = 1},
    {.name = "parent_task_id", .scalar = EV_U64, .offset = offsetof(task_created, parent_task_id), .count = 1},
    {.name = "request_seq", .scalar = EV_U64, .offset = offsetof(task_created, request_seq), .count = 1},
    {.name = "caller_id", .scalar = EV_U64, .offset = offsetof(task_created, caller_id), .count = 1},
    {.name = "spec_hash", .scalar = EV_U8, .offset = offsetof(task_created, spec_hash), .count = TASK_HASH_BYTES},
    {.name = "spec_bytes", .scalar = EV_U64, .offset = offsetof(task_created, spec_bytes), .count = 1},
    {.name = "issue_ref_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(task_created, issue_ref_bytes), .count = 1, .bounded = true, .low = 0, .high = TASK_ISSUE_REF_MAX},
    {.name = "repo_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(task_created, repo_bytes),
     .count = 1, .bounded = true, .low = 1, .high = TASK_REPO_MAX},
    {.name = "branch_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(task_created, branch_bytes),
     .count = 1, .bounded = true, .low = 1, .high = TASK_BRANCH_MAX},
    {.name = "title_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(task_created, title_bytes),
     .count = 1, .bounded = true, .low = 1, .high = TASK_TITLE_MAX},
    {.name = "priority", .scalar = EV_U8, .offset = offsetof(task_created, priority), .count = 1,
     .bounded = true, .low = TASK_PRIORITY_LOW, .high = TASK_PRIORITY_URGENT},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(task_created, source), .count = 1,
     .bounded = true, .low = TASK_SOURCE_ISSUE, .high = TASK_SOURCE_INTERNAL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(task_created, reserved),
     .count = TASK_CREATED_RESERVED},
};

static const ev_field task_refused_fields[] = {
    {.name = "task_id", .scalar = EV_U64, .offset = offsetof(task_refused, task_id), .count = 1},
    {.name = "request_seq", .scalar = EV_U64, .offset = offsetof(task_refused, request_seq), .count = 1},
    {.name = "detail_hash", .scalar = EV_U8, .offset = offsetof(task_refused, detail_hash), .count = TASK_HASH_BYTES},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(task_refused, reason), .count = 1,
     .bounded = true, .low = TASK_REFUSED_CAPACITY, .high = TASK_REFUSED_POLICY},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(task_refused, reserved),
     .count = TASK_REFUSED_RESERVED},
};

const ev_entry task_asked_entry = {
    .name = "task.asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(task_asked),
    .fields = task_asked_fields, .field_count = sizeof task_asked_fields / sizeof task_asked_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = TASK_TEXT_MAX};

const ev_entry task_created_entry = {
    .name = "task.created", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(task_created),
    .fields = task_created_fields, .field_count = sizeof task_created_fields / sizeof task_created_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = TASK_TEXT_MAX};

const ev_entry task_refused_entry = {
    .name = "task.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(task_refused),
    .fields = task_refused_fields, .field_count = sizeof task_refused_fields / sizeof task_refused_fields[0]};

static const ev_entry *const task_entries[] = {
    &call_asked_entry,
    &call_reply_entry,
    &declare_row_entry,
    &caller_ask_entry,
    &caller_known_entry,
    &caller_refused_entry,
    &clock_tick_entry,
    &clock_wake_entry,
    &task_asked_entry,
    &task_created_entry,
    &task_refused_entry,
};

static const ev_catalog *const task_libraries[] = {
    &call_library,
    &declare_library,
    &caller_library,
    &clock_library,
};

const ev_catalog factory_task_catalog = {
    .name = "factory.task",
    .scope = TASK_SCOPE,
    .entries = task_entries,
    .entry_count = sizeof task_entries / sizeof task_entries[0],
    .libraries = task_libraries,
    .library_count = sizeof task_libraries / sizeof task_libraries[0],
};
