#include "systems/posting/editorial/catalog/editorial_catalog.h"

static const ev_field editorial_posting_approver_set_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(editorial_posting_approver_set, person), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "enabled", .scalar = EV_U8, .offset = offsetof(editorial_posting_approver_set, enabled), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(editorial_posting_approver_set, reserved), .count = 3},
};

static const ev_field editorial_posting_editor_set_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(editorial_posting_editor_set, person), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "role", .scalar = EV_U8, .offset = offsetof(editorial_posting_editor_set, role), .count = 1, .bounded = true, .low = 0, .high = 2},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(editorial_posting_editor_set, reserved), .count = 3},
};

static const ev_field editorial_posting_audited_fields[] = {
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_posting_audited, post_id), .count = EDITORIAL_ID_BYTES},
    {.name = "call_conn", .scalar = EV_U64, .offset = offsetof(editorial_posting_audited, call_conn), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(editorial_posting_audited, person), .count = 1},
    {.name = "action", .scalar = EV_U8, .offset = offsetof(editorial_posting_audited, action), .count = 1, .bounded = true, .low = 0, .high = 23},
    {.name = "caller", .scalar = EV_U8, .offset = offsetof(editorial_posting_audited, caller), .count = 1, .bounded = true, .low = 0, .high = CALL_CALLER_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(editorial_posting_audited, outcome), .count = 1, .bounded = true, .low = 1, .high = 4},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(editorial_posting_audited, reason), .count = 1, .bounded = true, .low = 0, .high = 63},
};

static const ev_field editorial_posting_answered_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(editorial_posting_answered, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(editorial_posting_answered, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(editorial_posting_answered, call.ticket.tool),
     .count = 1, .bounded = true, .low = 0, .high = 159},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(editorial_posting_answered, call.ticket.caller),
     .count = 1, .bounded = true, .low = 1, .high = 3},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(editorial_posting_answered, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(editorial_posting_answered, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(editorial_posting_answered, call.address.system),
     .count = 1, .bounded = true, .low = 1, .high = 16},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(editorial_posting_answered, call.address.slot),
     .count = 1, .bounded = true, .low = 1, .high = 5},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(editorial_posting_answered, call.args_bytes),
     .count = 1, .bounded = true, .low = 0, .high = 65472},
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_posting_answered, post_id), .count = EDITORIAL_ID_BYTES},
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(editorial_posting_answered, event_id), .count = EDITORIAL_ID_BYTES},
    {.name = "period_from_utc", .scalar = EV_I64, .offset = offsetof(editorial_posting_answered, period_from_utc), .count = 1},
    {.name = "period_to_utc", .scalar = EV_I64, .offset = offsetof(editorial_posting_answered, period_to_utc), .count = 1},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_posting_answered, revision), .count = 1},
    {.name = "count", .scalar = EV_U16, .offset = offsetof(editorial_posting_answered, count), .count = 1},
    {.name = "refused_count", .scalar = EV_U16, .offset = offsetof(editorial_posting_answered, refused_count), .count = 1},
    {.name = "tail_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(editorial_posting_answered, tail_bytes),
     .count = 1, .bounded = true, .low = 0, .high = 4096},
    {.name = "action", .scalar = EV_U8, .offset = offsetof(editorial_posting_answered, action), .count = 1, .bounded = true, .low = 0, .high = 23},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(editorial_posting_answered, outcome), .count = 1, .bounded = true, .low = 1, .high = 5},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(editorial_posting_answered, reason), .count = 1, .bounded = true, .low = 0, .high = 63},
    {.name = "has_blob", .scalar = EV_U8, .offset = offsetof(editorial_posting_answered, has_blob), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(editorial_posting_answered, reserved), .count = 2},
};

static const ev_field editorial_posting_edit_blob_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(editorial_posting_edit_blob, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(editorial_posting_edit_blob, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(editorial_posting_edit_blob, call.ticket.tool),
     .count = 1, .bounded = true, .low = 0, .high = 159},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(editorial_posting_edit_blob, call.ticket.caller),
     .count = 1, .bounded = true, .low = 1, .high = 3},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(editorial_posting_edit_blob, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(editorial_posting_edit_blob, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(editorial_posting_edit_blob, call.address.system),
     .count = 1, .bounded = true, .low = 1, .high = 16},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(editorial_posting_edit_blob, call.address.slot),
     .count = 1, .bounded = true, .low = 1, .high = 5},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(editorial_posting_edit_blob, call.args_bytes),
     .count = 1, .bounded = true, .low = 0, .high = 65472},
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_posting_edit_blob, post_id), .count = EDITORIAL_ID_BYTES},
    {.name = "blob_hash", .scalar = EV_U8, .offset = offsetof(editorial_posting_edit_blob, blob_hash), .count = EDITORIAL_HASH_BYTES},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_posting_edit_blob, revision), .count = 1},
    {.name = "text_bytes", .scalar = EV_U16, .offset = offsetof(editorial_posting_edit_blob, text_bytes), .count = 1, .bounded = true, .low = 0, .high = 8192},
    {.name = "image_count", .scalar = EV_U8, .offset = offsetof(editorial_posting_edit_blob, image_count), .count = 1, .bounded = true, .low = 0, .high = 4},
    {.name = "has_images", .scalar = EV_U8, .offset = offsetof(editorial_posting_edit_blob, has_images), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "images", .scalar = EV_CHAR, .offset = offsetof(editorial_posting_edit_blob, images), .count = EDITORIAL_IMAGES_BYTES},
};

const ev_entry editorial_posting_approver_set_entry = {
    .name = "editorial.posting_approver_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_posting_approver_set), .fields = editorial_posting_approver_set_fields,
    .field_count = sizeof editorial_posting_approver_set_fields / sizeof editorial_posting_approver_set_fields[0]};

const ev_entry editorial_posting_editor_set_entry = {
    .name = "editorial.posting_editor_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_posting_editor_set), .fields = editorial_posting_editor_set_fields,
    .field_count = sizeof editorial_posting_editor_set_fields / sizeof editorial_posting_editor_set_fields[0]};

const ev_entry editorial_posting_audited_entry = {
    .name = "editorial.posting_audited", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_posting_audited), .fields = editorial_posting_audited_fields,
    .field_count = sizeof editorial_posting_audited_fields / sizeof editorial_posting_audited_fields[0]};

const ev_entry editorial_posting_answered_entry = {
    .name = "editorial.posting_answered", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_posting_answered), .fields = editorial_posting_answered_fields,
    .field_count = sizeof editorial_posting_answered_fields / sizeof editorial_posting_answered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_POSTING_TAIL_MAX};

const ev_entry editorial_posting_edit_blob_entry = {
    .name = "editorial.posting_edit_blob", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_posting_edit_blob), .fields = editorial_posting_edit_blob_fields,
    .field_count = sizeof editorial_posting_edit_blob_fields / sizeof editorial_posting_edit_blob_fields[0]};


static const ev_field editorial_desk_cleared_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(editorial_desk_cleared, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "site_id", .scalar = EV_U16, .offset = offsetof(editorial_desk_cleared, site_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT16_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(editorial_desk_cleared, reason), .count = 1,
     .bounded = true, .low = 1, .high = 11},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(editorial_desk_cleared, reserved),
     .count = 1},
};

const ev_entry editorial_desk_cleared_entry = {
    .name = "editorial.desk_cleared", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_desk_cleared), .fields = editorial_desk_cleared_fields,
    .field_count = sizeof editorial_desk_cleared_fields / sizeof editorial_desk_cleared_fields[0]};

static const ev_field editorial_setup_audited_fields[] = {
    {.name = "value_hash", .scalar = EV_U8, .offset = offsetof(editorial_setup_audited, value_hash), .count = EDITORIAL_HASH_BYTES},
    {.name = "call_conn", .scalar = EV_U64, .offset = offsetof(editorial_setup_audited, call_conn), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(editorial_setup_audited, person), .count = 1},
    {.name = "action", .scalar = EV_U16, .offset = offsetof(editorial_setup_audited, action), .count = 1, .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "caller", .scalar = EV_U8, .offset = offsetof(editorial_setup_audited, caller), .count = 1, .bounded = true, .low = 0, .high = CALL_CALLER_MAX},
    {.name = "setting_kind", .scalar = EV_U8, .offset = offsetof(editorial_setup_audited, setting_kind), .count = 1, .bounded = true, .low = 0, .high = 31},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(editorial_setup_audited, outcome), .count = 1, .bounded = true, .low = 1, .high = 4},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(editorial_setup_audited, reason), .count = 1, .bounded = true, .low = 0, .high = 63},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(editorial_setup_audited, reserved), .count = 6},
};
static const ev_field editorial_setup_show_wanted_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(editorial_setup_show_wanted, call.ticket.conn), .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(editorial_setup_show_wanted, call.ticket.person), .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(editorial_setup_show_wanted, call.ticket.tool),
     .count = 1, .bounded = true, .low = 0, .high = 159},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(editorial_setup_show_wanted, call.ticket.caller),
     .count = 1, .bounded = true, .low = 1, .high = 3},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(editorial_setup_show_wanted, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(editorial_setup_show_wanted, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16, .offset = offsetof(editorial_setup_show_wanted, call.address.system),
     .count = 1, .bounded = true, .low = 1, .high = 16},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(editorial_setup_show_wanted, call.address.slot),
     .count = 1, .bounded = true, .low = 1, .high = 5},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(editorial_setup_show_wanted, call.args_bytes),
     .count = 1, .bounded = true, .low = 0, .high = 65472},
    {.name = "section", .scalar = EV_U8, .offset = offsetof(editorial_setup_show_wanted, section), .count = 1, .bounded = true, .low = 0, .high = 5},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(editorial_setup_show_wanted, reserved), .count = 7},
};
const ev_entry editorial_setup_audited_entry = {
    .name = "editorial.setup_audited", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_setup_audited), .fields = editorial_setup_audited_fields,
    .field_count = sizeof editorial_setup_audited_fields / sizeof editorial_setup_audited_fields[0]};
const ev_entry editorial_setup_show_wanted_entry = {
    .name = "editorial.setup_show_wanted", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_setup_show_wanted), .fields = editorial_setup_show_wanted_fields,
    .field_count = sizeof editorial_setup_show_wanted_fields / sizeof editorial_setup_show_wanted_fields[0]};
