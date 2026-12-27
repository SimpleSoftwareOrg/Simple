#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/catalog/run_catalog.h"

static const ev_field run_patch_guarded_fields[] = {
    {.name = "run_id", .scalar = EV_U64, .offset = offsetof(run_patch_guarded, run_id), .count = 1},
    {.name = "list_bytes", .scalar = EV_U32, .offset = offsetof(run_patch_guarded, list_bytes), .count = 1},
    {.name = "files", .scalar = EV_U32, .offset = offsetof(run_patch_guarded, files), .count = 1},
    {.name = "owner_files", .scalar = EV_U32, .offset = offsetof(run_patch_guarded, owner_files), .count = 1},
    {.name = "unread_files", .scalar = EV_U32, .offset = offsetof(run_patch_guarded, unread_files), .count = 1},
    {.name = "rows_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(run_patch_guarded, rows_bytes), .count = 1,
     .bounded = true, .low = 0, .high = RUN_PATCH_GUARDED_ROWS_MAX},
    {.name = "spare_count", .scalar = EV_U32, .offset = offsetof(run_patch_guarded, spare_count), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry run_patch_guarded_entry = {
    .name = "run.patch.guarded", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(run_patch_guarded),
    .fields = run_patch_guarded_fields, .field_count = sizeof run_patch_guarded_fields / sizeof run_patch_guarded_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = RUN_PATCH_GUARDED_ROWS_MAX};
