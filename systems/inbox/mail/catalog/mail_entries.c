#include "systems/inbox/mail/catalog/mail_catalog.h"

static const ev_field mail_receive_message_fields[] = {
    {.name = "ext_id_hash", .scalar = EV_U8, .offset = offsetof(mail_receive_message, ext_id_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "thread_key_hash", .scalar = EV_U8, .offset = offsetof(mail_receive_message, thread_key_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "text_hash", .scalar = EV_U8, .offset = offsetof(mail_receive_message, text_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "sender_hash", .scalar = EV_U8, .offset = offsetof(mail_receive_message, sender_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "text_bytes", .scalar = EV_U32, .offset = offsetof(mail_receive_message, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MAIL_TEXT_BYTES_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(mail_receive_message, channel), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_receive_message, reserved), .count = 3},
};

static const ev_field mail_mark_state_fields[] = {
    {.name = "message_id", .scalar = EV_U8, .offset = offsetof(mail_mark_state, message_id),
     .count = MAIL_ID_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mail_mark_state, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_mark_state, reserved), .count = 4},
};

static const ev_field mail_retention_set_fields[] = {
    {.name = "open_days", .scalar = EV_U16, .offset = offsetof(mail_retention_set, open_days), .count = 1,
     .bounded = true, .low = MAIL_RETENTION_MIN_DAYS, .high = MAIL_RETENTION_MAX_DAYS},
    {.name = "closed_days", .scalar = EV_U16, .offset = offsetof(mail_retention_set, closed_days), .count = 1,
     .bounded = true, .low = MAIL_RETENTION_MIN_DAYS, .high = MAIL_RETENTION_MAX_DAYS},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(mail_retention_set, channel), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_retention_set, reserved), .count = 3},
};

static const ev_field mail_thread_opened_fields[] = {
    {.name = "thread_id", .scalar = EV_U8, .offset = offsetof(mail_thread_opened, thread_id),
     .count = MAIL_ID_BYTES},
    {.name = "opened_utc", .scalar = EV_I64, .offset = offsetof(mail_thread_opened, opened_utc), .count = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(mail_thread_opened, channel), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_thread_opened, reserved), .count = 7},
};

static const ev_field mail_message_received_fields[] = {
    {.name = "message_id", .scalar = EV_U8, .offset = offsetof(mail_message_received, message_id),
     .count = MAIL_ID_BYTES},
    {.name = "thread_id", .scalar = EV_U8, .offset = offsetof(mail_message_received, thread_id),
     .count = MAIL_ID_BYTES},
    {.name = "text_hash", .scalar = EV_U8, .offset = offsetof(mail_message_received, text_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "sender_hash", .scalar = EV_U8, .offset = offsetof(mail_message_received, sender_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "received_utc", .scalar = EV_I64, .offset = offsetof(mail_message_received, received_utc), .count = 1},
    {.name = "text_bytes", .scalar = EV_U32, .offset = offsetof(mail_message_received, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MAIL_TEXT_BYTES_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(mail_message_received, channel), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_message_received, reserved), .count = 3},
};

static const ev_field mail_state_changed_fields[] = {
    {.name = "message_id", .scalar = EV_U8, .offset = offsetof(mail_state_changed, message_id),
     .count = MAIL_ID_BYTES},
    {.name = "changed_utc", .scalar = EV_I64, .offset = offsetof(mail_state_changed, changed_utc), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mail_state_changed, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(mail_state_changed, channel), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_state_changed, reserved), .count = 3},
};

static const ev_field mail_message_removed_fields[] = {
    {.name = "message_id", .scalar = EV_U8, .offset = offsetof(mail_message_removed, message_id),
     .count = MAIL_ID_BYTES},
    {.name = "blob_hash", .scalar = EV_U8, .offset = offsetof(mail_message_removed, blob_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "removed_utc", .scalar = EV_I64, .offset = offsetof(mail_message_removed, removed_utc), .count = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(mail_message_removed, channel), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_CHANNELS_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(mail_message_removed, reason), .count = 1,
     .bounded = true, .low = MAIL_REMOVE_OPEN_RETENTION, .high = MAIL_REMOVE_CLOSED_RETENTION},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_message_removed, reserved), .count = 6},
};

static const ev_field mail_rejected_fields[] = {
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(mail_rejected, subject), .count = MAIL_ID_BYTES},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(mail_rejected, reason), .count = 1,
     .bounded = true, .low = MAIL_REJECT_FULL, .high = MAIL_REJECT_BAD_INPUT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_rejected, reserved), .count = 7},
};

const ev_entry mail_receive_message_entry = {
    .name = "mail.receive_message", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_receive_message),
    .fields = mail_receive_message_fields,
    .field_count = sizeof mail_receive_message_fields / sizeof mail_receive_message_fields[0]};

const ev_entry mail_mark_seen_entry = {
    .name = "mail.mark_seen", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_mark_state),
    .fields = mail_mark_state_fields,
    .field_count = sizeof mail_mark_state_fields / sizeof mail_mark_state_fields[0]};

const ev_entry mail_mark_answered_entry = {
    .name = "mail.mark_answered", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_mark_state),
    .fields = mail_mark_state_fields,
    .field_count = sizeof mail_mark_state_fields / sizeof mail_mark_state_fields[0]};

const ev_entry mail_mark_dropped_entry = {
    .name = "mail.mark_dropped", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_mark_state),
    .fields = mail_mark_state_fields,
    .field_count = sizeof mail_mark_state_fields / sizeof mail_mark_state_fields[0]};

const ev_entry mail_set_retention_entry = {
    .name = "mail.set_retention", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_retention_set),
    .fields = mail_retention_set_fields,
    .field_count = sizeof mail_retention_set_fields / sizeof mail_retention_set_fields[0]};

const ev_entry mail_thread_opened_entry = {
    .name = "mail.thread_opened", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_thread_opened),
    .fields = mail_thread_opened_fields,
    .field_count = sizeof mail_thread_opened_fields / sizeof mail_thread_opened_fields[0]};

const ev_entry mail_message_received_entry = {
    .name = "mail.message_received", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_message_received),
    .fields = mail_message_received_fields,
    .field_count = sizeof mail_message_received_fields / sizeof mail_message_received_fields[0]};

const ev_entry mail_message_seen_entry = {
    .name = "mail.message_seen", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_state_changed),
    .fields = mail_state_changed_fields,
    .field_count = sizeof mail_state_changed_fields / sizeof mail_state_changed_fields[0]};

const ev_entry mail_message_answered_entry = {
    .name = "mail.message_answered", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_state_changed),
    .fields = mail_state_changed_fields,
    .field_count = sizeof mail_state_changed_fields / sizeof mail_state_changed_fields[0]};

const ev_entry mail_message_dropped_entry = {
    .name = "mail.message_dropped", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_state_changed),
    .fields = mail_state_changed_fields,
    .field_count = sizeof mail_state_changed_fields / sizeof mail_state_changed_fields[0]};

const ev_entry mail_message_removed_entry = {
    .name = "mail.message_removed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_message_removed),
    .fields = mail_message_removed_fields,
    .field_count = sizeof mail_message_removed_fields / sizeof mail_message_removed_fields[0]};

const ev_entry mail_retention_set_entry = {
    .name = "mail.retention_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_retention_set),
    .fields = mail_retention_set_fields,
    .field_count = sizeof mail_retention_set_fields / sizeof mail_retention_set_fields[0]};

const ev_entry mail_rejected_entry = {
    .name = "mail.rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_rejected),
    .fields = mail_rejected_fields,
    .field_count = sizeof mail_rejected_fields / sizeof mail_rejected_fields[0]};
