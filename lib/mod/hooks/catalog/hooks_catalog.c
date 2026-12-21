#include "lib/mod/hooks/catalog/hooks_catalog.h"

static const ev_field hooks_received_fields[] = {
    {.name = "blob_hash", .scalar = EV_U8, .offset = offsetof(hooks_received, blob_hash),
     .count = HOOKS_RECEIVED_HASH_BYTES},
    {.name = "arrived_utc", .scalar = EV_I64, .offset = offsetof(hooks_received, arrived_utc), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "byte_count", .scalar = EV_U32, .offset = offsetof(hooks_received, byte_count), .count = 1,
     .bounded = true, .low = 0, .high = HOOKS_RECEIVED_BODY_BYTES_MAX},
    {.name = "product", .scalar = EV_U8, .offset = offsetof(hooks_received, product), .count = 1,
     .bounded = true, .low = HOOKS_RECEIVED_PRODUCT_PAGE, .high = HOOKS_RECEIVED_PRODUCT_INSTAGRAM},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(hooks_received, reserved),
     .count = HOOKS_RECEIVED_RESERVED_BYTES},
};

const ev_entry hooks_received_entry = {
    .name = "hooks.received", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(hooks_received), .fields = hooks_received_fields,
    .field_count = sizeof hooks_received_fields / sizeof hooks_received_fields[0]};

static const ev_entry *const hooks_entries[] = {&hooks_received_entry};

const ev_catalog hooks_library = {
    .name = "hooks",
    .scope = EV_SCOPE_LIBRARY,
    .entries = hooks_entries,
    .entry_count = sizeof hooks_entries / sizeof hooks_entries[0],
};
