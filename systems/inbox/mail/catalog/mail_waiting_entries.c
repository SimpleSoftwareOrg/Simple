#include "systems/inbox/mail/catalog/mail_catalog.h"

static const ev_field mail_waiting_summary_fields[] = {
    {.name = "oldest_received_utc", .scalar = EV_I64,
     .offset = offsetof(mail_waiting_summary, oldest_received_utc), .count = 1},
    {.name = "waiting_count", .scalar = EV_U32,
     .offset = offsetof(mail_waiting_summary, waiting_count), .count = 1,
     .bounded = true, .low = 0, .high = MAIL_WAITING_MESSAGES_MAX},
    {.name = "replies_pending_count", .scalar = EV_U32,
     .offset = offsetof(mail_waiting_summary, replies_pending_count), .count = 1,
     .bounded = true, .low = 0, .high = MAIL_WAITING_REPLIES_MAX},
};

const ev_entry mail_waiting_summary_entry = {
    .name = "mail.waiting_summary", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_waiting_summary), .fields = mail_waiting_summary_fields,
    .field_count = sizeof mail_waiting_summary_fields / sizeof mail_waiting_summary_fields[0]};

static const ev_field mail_waiting_for_posting_fields[] = {
    {.name = "oldest_received_utc", .scalar = EV_I64,
     .offset = offsetof(mail_waiting_for_posting, oldest_received_utc), .count = 1},
    {.name = "waiting_count", .scalar = EV_U32,
     .offset = offsetof(mail_waiting_for_posting, waiting_count), .count = 1,
     .bounded = true, .low = 0, .high = MAIL_WAITING_MESSAGES_MAX},
    {.name = "replies_pending_count", .scalar = EV_U32,
     .offset = offsetof(mail_waiting_for_posting, replies_pending_count), .count = 1,
     .bounded = true, .low = 0, .high = MAIL_WAITING_REPLIES_MAX},
};

const ev_entry mail_waiting_for_posting_entry = {
    .name = "mail.waiting_for_posting", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_waiting_for_posting), .fields = mail_waiting_for_posting_fields,
    .field_count = sizeof mail_waiting_for_posting_fields / sizeof mail_waiting_for_posting_fields[0]};
