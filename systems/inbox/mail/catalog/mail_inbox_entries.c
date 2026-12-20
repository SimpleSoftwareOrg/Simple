#include "systems/inbox/mail/catalog/mail_catalog.h"

static const ev_field mail_access_set_fields[] = {
    {.name = "thread_id", .scalar = EV_U8, .offset = offsetof(mail_access_set, thread_id), .count = MAIL_ID_BYTES},
    {.name = "end_utc", .scalar = EV_I64, .offset = offsetof(mail_access_set, end_utc), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mail_access_set, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "enabled", .scalar = EV_U8, .offset = offsetof(mail_access_set, enabled), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_access_set, reserved), .count = 3},
};

static const ev_field mail_thread_erased_fields[] = {
    {.name = "thread_id", .scalar = EV_U8, .offset = offsetof(mail_thread_erased, thread_id), .count = MAIL_ID_BYTES},
    {.name = "erased_utc", .scalar = EV_I64, .offset = offsetof(mail_thread_erased, erased_utc), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mail_thread_erased, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_thread_erased, reserved), .count = 4},
};

static const ev_field mail_inbox_viewed_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(mail_inbox_viewed, conn), .count = 1},
    {.name = "thread_id", .scalar = EV_U8, .offset = offsetof(mail_inbox_viewed, thread_id), .count = MAIL_ID_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mail_inbox_viewed, person), .count = 1},
    {.name = "items", .scalar = EV_U16, .offset = offsetof(mail_inbox_viewed, items), .count = 1},
    {.name = "action", .scalar = EV_U8, .offset = offsetof(mail_inbox_viewed, action), .count = 1,
     .bounded = true, .low = MAIL_INBOX_ACTION_NONE, .high = MAIL_INBOX_ACTION_AUDIT},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(mail_inbox_viewed, outcome), .count = 1,
     .bounded = true, .low = MAIL_INBOX_AUDIT_ALLOWED, .high = MAIL_INBOX_AUDIT_INVALID},
    {.name = "caller", .scalar = EV_U8, .offset = offsetof(mail_inbox_viewed, caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_inbox_viewed, reserved), .count = 7},
};

static const ev_field mail_inbox_answered_fields[] = {
    {.name = "call.ticket.conn", .scalar = EV_U64, .offset = offsetof(mail_inbox_answered, call.ticket.conn),
     .count = 1},
    {.name = "call.ticket.person", .scalar = EV_U32, .offset = offsetof(mail_inbox_answered, call.ticket.person),
     .count = 1},
    {.name = "call.ticket.tool", .scalar = EV_U16, .offset = offsetof(mail_inbox_answered, call.ticket.tool),
     .count = 1, .bounded = true, .low = 0, .high = CALL_TOOL_MAX},
    {.name = "call.ticket.caller", .scalar = EV_U8, .offset = offsetof(mail_inbox_answered, call.ticket.caller),
     .count = 1, .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "call.ticket.reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_inbox_answered, call.ticket.reserved), .count = 1},
    {.name = "call.starts", .scalar = EV_U64, .offset = offsetof(mail_inbox_answered, call.starts), .count = 1},
    {.name = "call.address.system", .scalar = EV_U16,
     .offset = offsetof(mail_inbox_answered, call.address.system), .count = 1,
     .bounded = true, .low = 1, .high = CALL_SYSTEM_MAX},
    {.name = "call.address.slot", .scalar = EV_U16, .offset = offsetof(mail_inbox_answered, call.address.slot),
     .count = 1, .bounded = true, .low = 1, .high = CALL_SLOT_MAX},
    {.name = "call.args_bytes", .scalar = EV_U32, .offset = offsetof(mail_inbox_answered, call.args_bytes),
     .count = 1, .bounded = true, .low = 0, .high = CALL_ARGS_MAX},
    {.name = "thread_id", .scalar = EV_U8, .offset = offsetof(mail_inbox_answered, thread_id), .count = MAIL_ID_BYTES},
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_inbox_answered, reply_id), .count = MAIL_ID_BYTES},
    {.name = "detail_utc", .scalar = EV_I64, .offset = offsetof(mail_inbox_answered, detail_utc), .count = 1},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(mail_inbox_answered, offset), .count = 1,
     .bounded = true, .low = 0, .high = MAIL_INBOX_OFFSET_MAX},
    {.name = "items", .scalar = EV_U16, .offset = offsetof(mail_inbox_answered, items), .count = 1},
    {.name = "action", .scalar = EV_U8, .offset = offsetof(mail_inbox_answered, action), .count = 1,
     .bounded = true, .low = MAIL_INBOX_ACTION_NONE, .high = MAIL_INBOX_ACTION_AUDIT},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(mail_inbox_answered, outcome), .count = 1,
     .bounded = true, .low = MAIL_INBOX_OUTCOME_ALLOWED, .high = MAIL_INBOX_OUTCOME_OWNER_ONLY},
    {.name = "reply_reason", .scalar = EV_U8, .offset = offsetof(mail_inbox_answered, reply_reason), .count = 1,
     .bounded = true, .low = 0, .high = MAIL_REPLY_REJECT_RECORD_WINDOW_CLOSED},
    {.name = "audit_show", .scalar = EV_U8, .offset = offsetof(mail_inbox_answered, audit_show), .count = 1,
     .bounded = true, .low = MAIL_INBOX_SHOW_NONE, .high = MAIL_INBOX_SHOW_REFUSED},
    {.name = "audit_filter_action", .scalar = EV_U8,
     .offset = offsetof(mail_inbox_answered, audit_filter_action), .count = 1,
     .bounded = true, .low = MAIL_INBOX_ACTION_NONE, .high = MAIL_INBOX_ACTION_AUDIT},
    {.name = "audit_filter_flags", .scalar = EV_U8,
     .offset = offsetof(mail_inbox_answered, audit_filter_flags), .count = 1,
     .bounded = true, .low = 0, .high = MAIL_INBOX_FILTER_MASK},
    {.name = "audit_filter_person", .scalar = EV_U32,
     .offset = offsetof(mail_inbox_answered, audit_filter_person), .count = 1},
    {.name = "from_day", .scalar = EV_I32, .offset = offsetof(mail_inbox_answered, from_day), .count = 1},
    {.name = "to_day", .scalar = EV_I32, .offset = offsetof(mail_inbox_answered, to_day), .count = 1},
};

const ev_entry mail_access_set_entry = {
    .name = "mail.access_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_access_set), .fields = mail_access_set_fields,
    .field_count = sizeof mail_access_set_fields / sizeof mail_access_set_fields[0]};

const ev_entry mail_thread_erased_entry = {
    .name = "mail.thread_erased", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_thread_erased), .fields = mail_thread_erased_fields,
    .field_count = sizeof mail_thread_erased_fields / sizeof mail_thread_erased_fields[0]};

const ev_entry mail_inbox_viewed_entry = {
    .name = "mail.inbox_viewed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_inbox_viewed), .fields = mail_inbox_viewed_fields,
    .field_count = sizeof mail_inbox_viewed_fields / sizeof mail_inbox_viewed_fields[0]};

static const ev_field mail_setup_viewed_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(mail_setup_viewed, conn), .count = 1},
    {.name = "thread_id", .scalar = EV_U8, .offset = offsetof(mail_setup_viewed, thread_id), .count = MAIL_ID_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mail_setup_viewed, person), .count = 1},
    {.name = "items", .scalar = EV_U16, .offset = offsetof(mail_setup_viewed, items), .count = 1},
    {.name = "action", .scalar = EV_U8, .offset = offsetof(mail_setup_viewed, action), .count = 1,
     .bounded = true, .low = MAIL_SETUP_ACTION_NONE, .high = MAIL_SETUP_ACTION_ERASE_THREAD},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(mail_setup_viewed, outcome), .count = 1,
     .bounded = true, .low = MAIL_INBOX_AUDIT_ALLOWED, .high = MAIL_INBOX_AUDIT_INVALID},
    {.name = "caller", .scalar = EV_U8, .offset = offsetof(mail_setup_viewed, caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_setup_viewed, reserved), .count = 7},
};

const ev_entry mail_setup_viewed_entry = {
    .name = "mail.setup_viewed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_setup_viewed), .fields = mail_setup_viewed_fields,
    .field_count = sizeof mail_setup_viewed_fields / sizeof mail_setup_viewed_fields[0]};

const ev_entry mail_inbox_answered_entry = {
    .name = "mail.inbox_answered", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_inbox_answered), .fields = mail_inbox_answered_fields,
    .field_count = sizeof mail_inbox_answered_fields / sizeof mail_inbox_answered_fields[0]};
