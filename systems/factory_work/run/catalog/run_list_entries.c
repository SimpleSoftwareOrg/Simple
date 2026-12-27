#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/catalog/run_catalog.h"

static const ev_field run_list_asked_fields[] = {
    {.name = "spare_long", .scalar = EV_U64, .offset = offsetof(run_list_asked, spare_long), .count = 1, .bounded = true, .low = 0, .high = 0},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(run_list_asked, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(run_list_asked, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry run_list_asked_entry = {
    .name = "run.list.asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_list_asked),
    .fields = run_list_asked_fields, .field_count = sizeof run_list_asked_fields / sizeof run_list_asked_fields[0]};

static const ev_field run_project_issues_fields[] = {
    {.name = "step_id", .scalar = EV_U64, .offset = offsetof(run_project_issues, step_id), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "spare_long", .scalar = EV_U64, .offset = offsetof(run_project_issues, spare_long), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(run_project_issues, project), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "count", .scalar = EV_U32, .offset = offsetof(run_project_issues, count), .count = 1,
     .bounded = true, .low = 0, .high = RUN_PROJECT_ISSUES_COUNT_MAX},
    {.name = "text_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(run_project_issues, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = RUN_PROJECT_ISSUES_TEXT_MAX},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(run_project_issues, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(run_project_issues, state), .count = 1,
     .bounded = true, .low = RUN_LIST_READ, .high = RUN_LIST_FAILED},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(run_project_issues, reason), .count = 1,
     .bounded = true, .low = 0, .high = RUN_WHY_STORE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(run_project_issues, reserved),
     .count = RUN_PROJECT_ISSUES_RESERVED},
};

const ev_entry run_project_issues_entry = {
    .name = "run.project.issues", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_project_issues),
    .fields = run_project_issues_fields, .field_count = sizeof run_project_issues_fields / sizeof run_project_issues_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = RUN_PROJECT_ISSUES_TEXT_MAX};

static const ev_field run_list_check_fields[] = {
    {.name = "step_id", .scalar = EV_U64, .offset = offsetof(run_list_check, step_id), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "length", .scalar = EV_U32, .offset = offsetof(run_list_check, length), .count = 1,
     .bounded = true, .low = 1, .high = RUN_LIST_CHECK_LENGTH_MAX},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(run_list_check, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(run_list_check, hash), .count = RUN_LIST_CHECK_HASH_BYTES},
};

const ev_entry run_list_check_entry = {
    .name = "run.list.check", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_list_check),
    .fields = run_list_check_fields, .field_count = sizeof run_list_check_fields / sizeof run_list_check_fields[0]};
