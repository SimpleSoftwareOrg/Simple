#include "systems/inbox/sources/catalog/sources_catalog.h"

static const ev_field sources_submit_site_fields[] = {
    {.name = "name", .scalar = EV_U8, .offset = offsetof(sources_submit_site, name),
     .count = SOURCES_SUBMIT_SITE_NAME_MAX},
    {.name = "name_bytes", .scalar = EV_U8, .offset = offsetof(sources_submit_site, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = SOURCES_SUBMIT_SITE_NAME_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_submit_site, reserved), .count = 7},
};

static const ev_field sources_submit_settings_fields[] = {
    {.name = "workers", .scalar = EV_U8, .offset = offsetof(sources_submit_settings, workers),
     .count = SOURCES_SUBMIT_WORKERS_BYTES},
    {.name = "rate_per_hour", .scalar = EV_U32, .offset = offsetof(sources_submit_settings, rate_per_hour), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_SUBMIT_RATE_MAX},
    {.name = "max_text_bytes", .scalar = EV_U32, .offset = offsetof(sources_submit_settings, max_text_bytes),
     .count = 1, .bounded = true, .low = 0, .high = SOURCES_SUBMIT_TEXT_BYTES_MAX},
    {.name = "worker_count", .scalar = EV_U8, .offset = offsetof(sources_submit_settings, worker_count), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_SUBMIT_WORKERS_MAX},
    {.name = "site_count", .scalar = EV_U8, .role = EV_TAIL_COUNT,
     .offset = offsetof(sources_submit_settings, site_count), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_SUBMIT_SITES_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_submit_settings, reserved), .count = 6},
};

static const ev_field sources_submit_seen_fields[] = {
    {.name = "dedup_hash", .scalar = EV_U8, .offset = offsetof(sources_submit_seen, dedup_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "worker_hash", .scalar = EV_U8, .offset = offsetof(sources_submit_seen, worker_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "submitted_utc", .scalar = EV_I64, .offset = offsetof(sources_submit_seen, submitted_utc), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "message_utc", .scalar = EV_I64, .offset = offsetof(sources_submit_seen, message_utc), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
};

static const ev_field sources_submit_refused_fields[] = {
    {.name = "worker_hash", .scalar = EV_U8, .offset = offsetof(sources_submit_refused, worker_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(sources_submit_refused, reason), .count = 1,
     .bounded = true, .low = SOURCES_SUBMIT_REASON_CALLER, .high = SOURCES_SUBMIT_REASON_DIGEST},
    {.name = "tool", .scalar = EV_U8, .offset = offsetof(sources_submit_refused, tool), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_SUBMIT_ASK_TOOLS - 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_submit_refused, reserved), .count = 6},
};

static const ev_field sources_submit_answered_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(sources_submit_answered, call.ticket.conn),
     .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(sources_submit_answered, call.ticket.person),
     .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(sources_submit_answered, call.ticket.tool),
     .count = 1, .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(sources_submit_answered, call.ticket.caller),
     .count = 1, .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_submit_answered, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(sources_submit_answered, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16,
     .offset = offsetof(sources_submit_answered, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(sources_submit_answered, call.address.slot),
     .count = 1, .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(sources_submit_answered, call.args_bytes),
     .count = 1, .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "known_bits", .scalar = EV_U32, .offset = offsetof(sources_submit_answered, known_bits), .count = 1},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(sources_submit_answered, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_SUBMIT_ANSWERED_TEXT_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(sources_submit_answered, outcome), .count = 1,
     .bounded = true, .low = SOURCES_SUBMIT_OUTCOME_STORED, .high = SOURCES_SUBMIT_OUTCOME_BROKEN},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(sources_submit_answered, reason), .count = 1,
     .bounded = true, .low = SOURCES_SUBMIT_REASON_NONE, .high = SOURCES_SUBMIT_REASON_DIGEST},
};

const ev_entry sources_submit_settings_entry = {
    .name = "sources.submit_settings", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_submit_settings),
    .fields = sources_submit_settings_fields,
    .field_count = sizeof sources_submit_settings_fields / sizeof sources_submit_settings_fields[0],
    .tail = EV_TAIL_RECORDS,
    .tail_max_bytes = SOURCES_SUBMIT_SITES_MAX * sizeof(sources_submit_site),
    .tail_record_bytes = sizeof(sources_submit_site),
    .tail_fields = sources_submit_site_fields,
    .tail_field_count = sizeof sources_submit_site_fields / sizeof sources_submit_site_fields[0]};

const ev_entry sources_submit_seen_entry = {
    .name = "sources.submit_seen", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_submit_seen),
    .fields = sources_submit_seen_fields,
    .field_count = sizeof sources_submit_seen_fields / sizeof sources_submit_seen_fields[0]};

const ev_entry sources_submit_refused_entry = {
    .name = "sources.submit_refused", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_submit_refused),
    .fields = sources_submit_refused_fields,
    .field_count = sizeof sources_submit_refused_fields / sizeof sources_submit_refused_fields[0]};

const ev_entry sources_submit_answered_entry = {
    .name = "sources.submit_answered", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_submit_answered),
    .fields = sources_submit_answered_fields,
    .field_count = sizeof sources_submit_answered_fields / sizeof sources_submit_answered_fields[0],
    .tail = EV_TAIL_TEXT,
    .tail_max_bytes = SOURCES_SUBMIT_ANSWERED_TEXT_MAX};

static const ev_field sources_source_enabled_set_fields[] = {
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(sources_source_enabled_set, channel), .count = 1,
     .bounded = true, .low = 1, .high = SOURCES_CHANNELS_MAX},
    {.name = "enabled", .scalar = EV_U8, .offset = offsetof(sources_source_enabled_set, enabled), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_source_enabled_set, reserved), .count = 6},
};

static const ev_field sources_setup_viewed_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(sources_setup_viewed, conn), .count = 1},
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(sources_setup_viewed, subject), .count = 16},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(sources_setup_viewed, person), .count = 1},
    {.name = "items", .scalar = EV_U16, .offset = offsetof(sources_setup_viewed, items), .count = 1},
    {.name = "action", .scalar = EV_U8, .offset = offsetof(sources_setup_viewed, action), .count = 1,
     .bounded = true, .low = SOURCES_SETUP_ACTION_NONE, .high = SOURCES_SETUP_ACTION_CALLER_REMOVE},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(sources_setup_viewed, outcome), .count = 1,
     .bounded = true, .low = SOURCES_SETUP_AUDIT_ALLOWED, .high = SOURCES_SETUP_AUDIT_INVALID},
    {.name = "caller", .scalar = EV_U8, .offset = offsetof(sources_setup_viewed, caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_setup_viewed, reserved), .count = 7},
};

const ev_entry sources_source_enabled_set_entry = {
    .name = "sources.source_enabled_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_source_enabled_set),
    .fields = sources_source_enabled_set_fields,
    .field_count = sizeof sources_source_enabled_set_fields / sizeof sources_source_enabled_set_fields[0]};

const ev_entry sources_setup_viewed_entry = {
    .name = "sources.setup_viewed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_setup_viewed),
    .fields = sources_setup_viewed_fields,
    .field_count = sizeof sources_setup_viewed_fields / sizeof sources_setup_viewed_fields[0]};
