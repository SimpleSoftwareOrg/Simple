#include "lib/mod/mcpserve/catalog/mcpserve_catalog.h"

static const ev_field mcpserve_pending_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(mcpserve_pending, conn), .count = 1},
    {.name = "due_us", .scalar = EV_I64, .offset = offsetof(mcpserve_pending, due_us), .count = 1},
    {.name = "family", .scalar = EV_U16, .offset = offsetof(mcpserve_pending, family), .count = 1,
     .bounded = true, .low = 0, .high = MCPSERVE_FAMILY_MAX},
    {.name = "action", .scalar = EV_U16, .offset = offsetof(mcpserve_pending, action), .count = 1,
     .bounded = true, .low = 0, .high = MCPSERVE_ACTION_MAX},
    {.name = "tool", .scalar = EV_U16, .offset = offsetof(mcpserve_pending, tool), .count = 1,
     .bounded = true, .low = 0, .high = MCPSERVE_TOOL_MAX},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(mcpserve_pending, state), .count = 1,
     .bounded = true, .low = MCPSERVE_SENT, .high = MCPSERVE_PARKED},
    {.name = "reader", .scalar = EV_U8, .offset = offsetof(mcpserve_pending, reader), .count = 1,
     .bounded = true, .low = 0, .high = MCPSERVE_READER_MAX},
    {.name = "id_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(mcpserve_pending, id_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MCPSERVE_ID_MAX},
    {.name = "version_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(mcpserve_pending, version_bytes),
     .count = 1, .bounded = true, .low = 0, .high = MCPSERVE_HEAD_PARTS_MAX},
    {.name = "method_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(mcpserve_pending, method_bytes),
     .count = 1, .bounded = true, .low = 0, .high = MCPSERVE_HEAD_PARTS_MAX},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(mcpserve_pending, name_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MCPSERVE_HEAD_PARTS_MAX},
    {.name = "email_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(mcpserve_pending, email_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MCPSERVE_EMAIL_MAX},
    {.name = "headers", .scalar = EV_U8, .offset = offsetof(mcpserve_pending, headers), .count = 1,
     .bounded = true, .low = 0, .high = 7},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(mcpserve_pending, reserved), .count = 1},
    {.name = "args_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(mcpserve_pending, args_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MCPSERVE_PENDING_TAIL_MAX},
};

static const ev_field mcpserve_resumed_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(mcpserve_resumed, conn), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mcpserve_resumed, person), .count = 1},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(mcpserve_resumed, outcome), .count = 1,
     .bounded = true, .low = MCPSERVE_RESUMED_SENT, .high = MCPSERVE_RESUMED_REFUSED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(mcpserve_resumed, reserved),
     .count = MCPSERVE_RESUMED_RESERVED_BYTES},
};

static const ev_field mcpserve_answer_kept_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(mcpserve_answer_kept, conn), .count = 1},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(mcpserve_answer_kept, bytes), .count = 1,
     .bounded = true, .low = 1, .high = MCPSERVE_KEPT_MAX},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(mcpserve_answer_kept, how), .count = 1,
     .bounded = true, .low = MCPSERVE_KEPT_SEEN, .high = MCPSERVE_KEPT_BY_BLOB},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(mcpserve_answer_kept, reserved),
     .count = MCPSERVE_KEPT_RESERVED_BYTES},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(mcpserve_answer_kept, hash), .count = MCPSERVE_KEPT_HASH_BYTES},
};

static const ev_field mcpserve_answer_mended_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(mcpserve_answer_mended, conn), .count = 1},
    {.name = "replaced", .scalar = EV_U32, .offset = offsetof(mcpserve_answer_mended, replaced), .count = 1,
     .bounded = true, .low = 1, .high = MCPSERVE_MENDED_MAX},
    {.name = "family", .scalar = EV_U16, .offset = offsetof(mcpserve_answer_mended, family), .count = 1,
     .bounded = true, .low = 0, .high = MCPSERVE_FAMILY_MAX},
    {.name = "action", .scalar = EV_U16, .offset = offsetof(mcpserve_answer_mended, action), .count = 1,
     .bounded = true, .low = 0, .high = MCPSERVE_ACTION_MAX},
};

const ev_entry mcpserve_pending_entry = {
    .name = "mcpserve.pending", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(mcpserve_pending),
    .fields = mcpserve_pending_fields, .field_count = sizeof mcpserve_pending_fields / sizeof mcpserve_pending_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = MCPSERVE_PENDING_TAIL_MAX};

const ev_entry mcpserve_resumed_entry = {
    .name = "mcpserve.resumed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(mcpserve_resumed),
    .fields = mcpserve_resumed_fields, .field_count = sizeof mcpserve_resumed_fields / sizeof mcpserve_resumed_fields[0]};

const ev_entry mcpserve_answer_kept_entry = {
    .name = "mcpserve.answer_kept", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(mcpserve_answer_kept),
    .fields = mcpserve_answer_kept_fields,
    .field_count = sizeof mcpserve_answer_kept_fields / sizeof mcpserve_answer_kept_fields[0]};

const ev_entry mcpserve_answer_mended_entry = {
    .name = "mcpserve.answer_mended", .border = EV_EXTERNAL, .use = EV_RECORDED_ONLY,
    .fixed_bytes = sizeof(mcpserve_answer_mended), .fields = mcpserve_answer_mended_fields,
    .field_count = sizeof mcpserve_answer_mended_fields / sizeof mcpserve_answer_mended_fields[0]};

static const ev_entry *const mcpserve_entries[] = {&mcpserve_pending_entry, &mcpserve_resumed_entry,
                                                   &mcpserve_answer_kept_entry, &mcpserve_answer_mended_entry};

const ev_catalog mcpserve_library = {
    .name = "mcpserve",
    .scope = EV_SCOPE_LIBRARY,
    .entries = mcpserve_entries,
    .entry_count = sizeof mcpserve_entries / sizeof mcpserve_entries[0],
};
