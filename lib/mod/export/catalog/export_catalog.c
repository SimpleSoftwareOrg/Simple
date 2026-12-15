#include "lib/mod/export/catalog/export_catalog.h"

static const ev_field export_write_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(export_write, starts), .count = 1},
    {.name = "stream", .scalar = EV_U64, .offset = offsetof(export_write, stream), .count = 1},
    {.name = "case_id", .scalar = EV_U32, .offset = offsetof(export_write, case_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(export_write, editor), .count = 1},
};

static const ev_field export_written_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(export_written, starts), .count = 1},
    {.name = "stream", .scalar = EV_U64, .offset = offsetof(export_written, stream), .count = 1},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(export_written, bytes), .count = 1,
     .bounded = true, .low = 0, .high = EXPORT_BYTES_LIMIT},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(export_written, outcome), .count = 1,
     .bounded = true, .low = EXPORT_OK, .high = EXPORT_DISK},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(export_written, reserved), .count = EXPORT_WRITTEN_RESERVED},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(export_written, hash), .count = EXPORT_HASH_BYTES},
};

static const ev_field export_drop_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(export_drop, starts), .count = 1},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(export_drop, hash), .count = EXPORT_HASH_BYTES},
};

const ev_entry export_write_entry = {
    .name = "export.write", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(export_write),
    .fields = export_write_fields, .field_count = sizeof export_write_fields / sizeof export_write_fields[0]};

const ev_entry export_written_entry = {
    .name = "export.written", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(export_written),
    .fields = export_written_fields, .field_count = sizeof export_written_fields / sizeof export_written_fields[0]};

const ev_entry export_drop_entry = {
    .name = "export.drop", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(export_drop),
    .fields = export_drop_fields, .field_count = sizeof export_drop_fields / sizeof export_drop_fields[0]};

static const ev_entry *const export_entries[] = {
    &export_write_entry,
    &export_written_entry,
    &export_drop_entry,
};

const ev_catalog export_library = {
    .name = "export",
    .scope = EV_SCOPE_LIBRARY,
    .entries = export_entries,
    .entry_count = sizeof export_entries / sizeof export_entries[0],
};
