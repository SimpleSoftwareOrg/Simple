#include "systems/inbox/mail/catalog/mail_catalog.h"

static const ev_field mail_thread_linked_fields[] = {
    {.name = "thread_id", .scalar = EV_U8, .offset = offsetof(mail_thread_linked, thread_id), .count = MAIL_ID_BYTES},
    {.name = "linked_utc", .scalar = EV_I64, .offset = offsetof(mail_thread_linked, linked_utc), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "person_id", .scalar = EV_U32, .offset = offsetof(mail_thread_linked, person_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "linked_by", .scalar = EV_U32, .offset = offsetof(mail_thread_linked, linked_by), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
};

static const ev_field mail_thread_unlinked_fields[] = {
    {.name = "thread_id", .scalar = EV_U8, .offset = offsetof(mail_thread_unlinked, thread_id), .count = MAIL_ID_BYTES},
    {.name = "unlinked_utc", .scalar = EV_I64, .offset = offsetof(mail_thread_unlinked, unlinked_utc), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "person_id", .scalar = EV_U32, .offset = offsetof(mail_thread_unlinked, person_id), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "unlinked_by", .scalar = EV_U32, .offset = offsetof(mail_thread_unlinked, unlinked_by), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
};

static const ev_field mail_link_viewed_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(mail_link_viewed, conn), .count = 1},
    {.name = "thread_id", .scalar = EV_U8, .offset = offsetof(mail_link_viewed, thread_id), .count = MAIL_ID_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mail_link_viewed, person), .count = 1},
    {.name = "items", .scalar = EV_U16, .offset = offsetof(mail_link_viewed, items), .count = 1},
    {.name = "action", .scalar = EV_U8, .offset = offsetof(mail_link_viewed, action), .count = 1,
     .bounded = true, .low = MAIL_LINK_ACTION_NONE, .high = MAIL_LINK_ACTION_UNLINK},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(mail_link_viewed, outcome), .count = 1,
     .bounded = true, .low = MAIL_INBOX_AUDIT_ALLOWED, .high = MAIL_INBOX_AUDIT_INVALID},
    {.name = "caller", .scalar = EV_U8, .offset = offsetof(mail_link_viewed, caller), .count = 1,
     .bounded = true, .low = CALL_CALLER_PERSON, .high = CALL_CALLER_LOGGED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_link_viewed, reserved), .count = 7},
};

const ev_entry mail_thread_linked_entry = {
    .name = "mail.thread_linked", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_thread_linked), .fields = mail_thread_linked_fields,
    .field_count = sizeof mail_thread_linked_fields / sizeof mail_thread_linked_fields[0]};

const ev_entry mail_thread_unlinked_entry = {
    .name = "mail.thread_unlinked", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_thread_unlinked), .fields = mail_thread_unlinked_fields,
    .field_count = sizeof mail_thread_unlinked_fields / sizeof mail_thread_unlinked_fields[0]};

const ev_entry mail_link_viewed_entry = {
    .name = "mail.link_viewed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_link_viewed), .fields = mail_link_viewed_fields,
    .field_count = sizeof mail_link_viewed_fields / sizeof mail_link_viewed_fields[0]};
