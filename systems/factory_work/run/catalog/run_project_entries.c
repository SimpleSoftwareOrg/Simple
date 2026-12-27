#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/catalog/run_catalog.h"

static const ev_field run_project_asked_fields[] = {
    {.name = "call_seq", .scalar = EV_U64, .offset = offsetof(run_project_asked, call_seq), .count = 1},
    {.name = "item", .scalar = EV_U64, .offset = offsetof(run_project_asked, item), .count = 1},
    {.name = "read_run", .scalar = EV_U64, .offset = offsetof(run_project_asked, read_run), .count = 1},
    {.name = "step_seq", .scalar = EV_U64, .offset = offsetof(run_project_asked, step_seq), .count = 1},
    {.name = "step_cluster", .scalar = EV_U32, .offset = offsetof(run_project_asked, step_cluster), .count = 1},
    {.name = "step_epoch", .scalar = EV_U32, .offset = offsetof(run_project_asked, step_epoch), .count = 1},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(run_project_asked, project), .count = 1,
     .bounded = true, .low = RUN_PROJECT_FIRST, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(run_project_asked, version), .count = 1},
    {.name = "issue", .scalar = EV_U32, .offset = offsetof(run_project_asked, issue), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(run_project_asked, person), .count = 1},
    {.name = "wall_limit_ms", .scalar = EV_U32, .offset = offsetof(run_project_asked, wall_limit_ms), .count = 1},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(run_project_asked, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "steps", .scalar = EV_U16, .offset = offsetof(run_project_asked, steps), .count = 1},
    {.name = "given", .scalar = EV_U8, .offset = offsetof(run_project_asked, given), .count = 1,
     .bounded = true, .low = 0, .high = RUN_GIVEN_MOST},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(run_project_asked, source), .count = 1,
     .bounded = true, .low = RUN_SOURCE_SCREEN, .high = RUN_SOURCE_TOOL},
    {.name = "role", .scalar = EV_U8, .offset = offsetof(run_project_asked, role), .count = 1,
     .bounded = true, .low = RUN_ROLE_BUILDING, .high = RUN_ROLE_READING},
    {.name = "program", .scalar = EV_U8, .offset = offsetof(run_project_asked, program), .count = 1,
     .bounded = true, .low = RUN_PROGRAM_OF_SETTINGS, .high = RUN_PROGRAM_MOST},
    {.name = "starter", .scalar = EV_U8, .offset = offsetof(run_project_asked, starter), .count = 1,
     .bounded = true, .low = RUN_STARTER_UNKNOWN, .high = RUN_STARTER_ITEM},
    {.name = "spare_code", .scalar = EV_U8, .offset = offsetof(run_project_asked, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_long", .scalar = EV_U64, .offset = offsetof(run_project_asked, spare_long), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field run_project_set_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_project_set, run_id), .count = 1},
    {.name = "item", .scalar = EV_U64, .offset = offsetof(run_project_set, item), .count = 1},
    {.name = "read_run", .scalar = EV_U64, .offset = offsetof(run_project_set, read_run), .count = 1},
    {.name = "step_seq", .scalar = EV_U64, .offset = offsetof(run_project_set, step_seq), .count = 1},
    {.name = "step_cluster", .scalar = EV_U32, .offset = offsetof(run_project_set, step_cluster), .count = 1},
    {.name = "step_epoch", .scalar = EV_U32, .offset = offsetof(run_project_set, step_epoch), .count = 1},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(run_project_set, project), .count = 1,
     .bounded = true, .low = RUN_PROJECT_FIRST, .high = UINT32_MAX},
    {.name = "version", .scalar = EV_U32, .offset = offsetof(run_project_set, version), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(run_project_set, person), .count = 1},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(run_project_set, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "role", .scalar = EV_U8, .offset = offsetof(run_project_set, role), .count = 1,
     .bounded = true, .low = RUN_ROLE_BUILDING, .high = RUN_ROLE_READING},
    {.name = "program", .scalar = EV_U8, .offset = offsetof(run_project_set, program), .count = 1,
     .bounded = true, .low = RUN_PROGRAM_OF_SETTINGS, .high = RUN_PROGRAM_MOST},
    {.name = "starter", .scalar = EV_U8, .offset = offsetof(run_project_set, starter), .count = 1,
     .bounded = true, .low = RUN_STARTER_UNKNOWN, .high = RUN_STARTER_ITEM},
    {.name = "spare_code", .scalar = EV_U8, .offset = offsetof(run_project_set, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_count", .scalar = EV_U32, .offset = offsetof(run_project_set, spare_count), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field run_read_over_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_read_over, run_id), .count = 1},
    {.name = "read_run", .scalar = EV_U64, .offset = offsetof(run_read_over, read_run), .count = 1},
    {.name = "item", .scalar = EV_U64, .offset = offsetof(run_read_over, item), .count = 1},
    {.name = "step_seq", .scalar = EV_U64, .offset = offsetof(run_read_over, step_seq), .count = 1},
    {.name = "step_cluster", .scalar = EV_U32, .offset = offsetof(run_read_over, step_cluster), .count = 1},
    {.name = "step_epoch", .scalar = EV_U32, .offset = offsetof(run_read_over, step_epoch), .count = 1},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(run_read_over, project), .count = 1,
     .bounded = true, .low = RUN_PROJECT_FIRST, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(run_read_over, person), .count = 1},
    {.name = "text_bytes", .scalar = EV_U32, .offset = offsetof(run_read_over, text_bytes), .count = 1},
    {.name = "must_fix", .scalar = EV_U16, .offset = offsetof(run_read_over, must_fix), .count = 1},
    {.name = "notes", .scalar = EV_U16, .offset = offsetof(run_read_over, notes), .count = 1},
    {.name = "base", .scalar = EV_U8, .offset = offsetof(run_read_over, base), .count = RUN_READ_COMMIT_LONG},
    {.name = "head", .scalar = EV_U8, .offset = offsetof(run_read_over, head), .count = RUN_READ_COMMIT_LONG},
    {.name = "patch", .scalar = EV_U8, .offset = offsetof(run_read_over, patch), .count = RUN_READ_HASH_BYTES},
    {.name = "text", .scalar = EV_U8, .offset = offsetof(run_read_over, text), .count = RUN_READ_HASH_BYTES},
    {.name = "rules", .scalar = EV_U8, .offset = offsetof(run_read_over, rules), .count = RUN_READ_HASH_BYTES},
    {.name = "verdict", .scalar = EV_U8, .offset = offsetof(run_read_over, verdict), .count = 1,
     .bounded = true, .low = RUN_READ_YES, .high = RUN_READ_NO_ANSWER},
    {.name = "commit_bytes", .scalar = EV_U8, .offset = offsetof(run_read_over, commit_bytes), .count = 1,
     .bounded = true, .low = RUN_READ_COMMIT_SHORT, .high = RUN_READ_COMMIT_LONG},
    {.name = "program", .scalar = EV_U8, .offset = offsetof(run_read_over, program), .count = 1,
     .bounded = true, .low = RUN_PROGRAM_OF_SETTINGS, .high = RUN_PROGRAM_MOST},
    {.name = "reader", .scalar = EV_U8, .offset = offsetof(run_read_over, reader), .count = 1,
     .bounded = true, .low = RUN_READER_FIRST, .high = RUN_READER_SECOND},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(run_read_over, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry run_project_asked_entry = {
    .name = "run.project.asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_project_asked),
    .fields = run_project_asked_fields, .field_count = sizeof run_project_asked_fields / sizeof run_project_asked_fields[0]};

const ev_entry run_project_set_entry = {
    .name = "run.project.set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_project_set),
    .fields = run_project_set_fields, .field_count = sizeof run_project_set_fields / sizeof run_project_set_fields[0]};

const ev_entry run_read_over_entry = {
    .name = "run.read_over", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_read_over),
    .fields = run_read_over_fields, .field_count = sizeof run_read_over_fields / sizeof run_read_over_fields[0]};
