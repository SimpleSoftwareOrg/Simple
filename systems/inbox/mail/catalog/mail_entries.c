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

static const ev_field mail_reply_draft_fields[] = {
    {.name = "thread_id", .scalar = EV_U8, .offset = offsetof(mail_reply_draft, thread_id), .count = MAIL_ID_BYTES},
    {.name = "text_hash", .scalar = EV_U8, .offset = offsetof(mail_reply_draft, text_hash), .count = MAIL_HASH_BYTES},
    {.name = "nonce", .scalar = EV_U8, .offset = offsetof(mail_reply_draft, nonce), .count = MAIL_ID_BYTES},
    {.name = "text_bytes", .scalar = EV_U32, .offset = offsetof(mail_reply_draft, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MAIL_TEXT_BYTES_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mail_reply_draft, person), .count = 1},
    {.name = "author_kind", .scalar = EV_U8, .offset = offsetof(mail_reply_draft, author_kind), .count = 1,
     .bounded = true, .low = MAIL_AUTHOR_PERSON, .high = MAIL_AUTHOR_MODEL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_draft, reserved), .count = 7},
};

static const ev_field mail_reply_edit_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_reply_edit, reply_id), .count = MAIL_ID_BYTES},
    {.name = "text_hash", .scalar = EV_U8, .offset = offsetof(mail_reply_edit, text_hash), .count = MAIL_HASH_BYTES},
    {.name = "text_bytes", .scalar = EV_U32, .offset = offsetof(mail_reply_edit, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MAIL_TEXT_BYTES_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mail_reply_edit, person), .count = 1},
    {.name = "author_kind", .scalar = EV_U8, .offset = offsetof(mail_reply_edit, author_kind), .count = 1,
     .bounded = true, .low = MAIL_AUTHOR_PERSON, .high = MAIL_AUTHOR_MODEL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_edit, reserved), .count = 7},
};

static const ev_field mail_reply_rewrite_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_reply_rewrite, reply_id), .count = MAIL_ID_BYTES},
    {.name = "text_hash", .scalar = EV_U8, .offset = offsetof(mail_reply_rewrite, text_hash), .count = MAIL_HASH_BYTES},
    {.name = "text_bytes", .scalar = EV_U32, .offset = offsetof(mail_reply_rewrite, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MAIL_TEXT_BYTES_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mail_reply_rewrite, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_rewrite, reserved), .count = 8},
};

static const ev_field mail_reply_approve_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_reply_approve, reply_id), .count = MAIL_ID_BYTES},
    {.name = "expected_hash", .scalar = EV_U8, .offset = offsetof(mail_reply_approve, expected_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(mail_reply_approve, revision), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mail_reply_approve, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_approve, reserved), .count = 8},
};

static const ev_field mail_reply_withdraw_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_reply_withdraw, reply_id), .count = MAIL_ID_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mail_reply_withdraw, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_withdraw, reserved), .count = 4},
};

static const ev_field mail_reply_resolve_unknown_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_reply_resolve_unknown, reply_id),
     .count = MAIL_ID_BYTES},
    {.name = "far_id_hash", .scalar = EV_U8, .offset = offsetof(mail_reply_resolve_unknown, far_id_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mail_reply_resolve_unknown, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "resolution", .scalar = EV_U8, .offset = offsetof(mail_reply_resolve_unknown, resolution), .count = 1,
     .bounded = true, .low = MAIL_RESOLVE_SENT, .high = MAIL_RESOLVE_NOT_SENT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_resolve_unknown, reserved), .count = 11},
};

static const ev_field mail_answer_window_set_fields[] = {
    {.name = "window_s", .scalar = EV_U32, .offset = offsetof(mail_answer_window_set, window_s), .count = 1,
     .bounded = true, .low = 0, .high = MAIL_ANSWER_WINDOW_MAX_S},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(mail_answer_window_set, channel), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_answer_window_set, reserved), .count = 3},
};

static const ev_field mail_reply_drafted_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_reply_drafted, reply_id), .count = MAIL_ID_BYTES},
    {.name = "thread_id", .scalar = EV_U8, .offset = offsetof(mail_reply_drafted, thread_id), .count = MAIL_ID_BYTES},
    {.name = "recipient_mark_hash", .scalar = EV_U8, .offset = offsetof(mail_reply_drafted, recipient_mark_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "text_hash", .scalar = EV_U8, .offset = offsetof(mail_reply_drafted, text_hash), .count = MAIL_HASH_BYTES},
    {.name = "created_utc", .scalar = EV_I64, .offset = offsetof(mail_reply_drafted, created_utc), .count = 1},
    {.name = "text_bytes", .scalar = EV_U32, .offset = offsetof(mail_reply_drafted, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MAIL_TEXT_BYTES_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mail_reply_drafted, person), .count = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(mail_reply_drafted, channel), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_CHANNELS_MAX},
    {.name = "author_kind", .scalar = EV_U8, .offset = offsetof(mail_reply_drafted, author_kind), .count = 1,
     .bounded = true, .low = MAIL_AUTHOR_PERSON, .high = MAIL_AUTHOR_MODEL},
    {.name = "disclosure", .scalar = EV_U8, .offset = offsetof(mail_reply_drafted, disclosure), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_drafted, reserved), .count = 5},
};

static const ev_field mail_reply_revised_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_reply_revised, reply_id), .count = MAIL_ID_BYTES},
    {.name = "text_hash", .scalar = EV_U8, .offset = offsetof(mail_reply_revised, text_hash), .count = MAIL_HASH_BYTES},
    {.name = "changed_utc", .scalar = EV_I64, .offset = offsetof(mail_reply_revised, changed_utc), .count = 1},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(mail_reply_revised, revision), .count = 1,
     .bounded = true, .low = 2, .high = UINT32_MAX},
    {.name = "text_bytes", .scalar = EV_U32, .offset = offsetof(mail_reply_revised, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MAIL_TEXT_BYTES_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mail_reply_revised, person), .count = 1},
    {.name = "author_kind", .scalar = EV_U8, .offset = offsetof(mail_reply_revised, author_kind), .count = 1,
     .bounded = true, .low = MAIL_AUTHOR_PERSON, .high = MAIL_AUTHOR_MODEL},
    {.name = "disclosure", .scalar = EV_U8, .offset = offsetof(mail_reply_revised, disclosure), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_revised, reserved), .count = 2},
};

static const ev_field mail_reply_approved_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_reply_approved, reply_id), .count = MAIL_ID_BYTES},
    {.name = "approved_hash", .scalar = EV_U8, .offset = offsetof(mail_reply_approved, approved_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "approved_utc", .scalar = EV_I64, .offset = offsetof(mail_reply_approved, approved_utc), .count = 1},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(mail_reply_approved, revision), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mail_reply_approved, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "disclosure", .scalar = EV_U8, .offset = offsetof(mail_reply_approved, disclosure), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_approved, reserved), .count = 7},
};

static const ev_field mail_reply_ready_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_reply_ready, reply_id), .count = MAIL_ID_BYTES},
    {.name = "thread_id", .scalar = EV_U8, .offset = offsetof(mail_reply_ready, thread_id), .count = MAIL_ID_BYTES},
    {.name = "recipient_mark_hash", .scalar = EV_U8, .offset = offsetof(mail_reply_ready, recipient_mark_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "text_hash", .scalar = EV_U8, .offset = offsetof(mail_reply_ready, text_hash), .count = MAIL_HASH_BYTES},
    {.name = "ready_utc", .scalar = EV_I64, .offset = offsetof(mail_reply_ready, ready_utc), .count = 1},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(mail_reply_ready, revision), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "text_bytes", .scalar = EV_U32, .offset = offsetof(mail_reply_ready, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = MAIL_TEXT_BYTES_MAX},
    {.name = "approved_by", .scalar = EV_U32, .offset = offsetof(mail_reply_ready, approved_by), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(mail_reply_ready, channel), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_CHANNELS_MAX},
    {.name = "disclosure", .scalar = EV_U8, .offset = offsetof(mail_reply_ready, disclosure), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_ready, reserved), .count = 2},
};

static const ev_field mail_reply_sent_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_reply_sent, reply_id), .count = MAIL_ID_BYTES},
    {.name = "far_id_hash", .scalar = EV_U8, .offset = offsetof(mail_reply_sent, far_id_hash), .count = MAIL_HASH_BYTES},
    {.name = "sent_utc", .scalar = EV_I64, .offset = offsetof(mail_reply_sent, sent_utc), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_sent, reserved), .count = 8},
};

static const ev_field mail_reply_failed_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_reply_failed, reply_id), .count = MAIL_ID_BYTES},
    {.name = "failed_utc", .scalar = EV_I64, .offset = offsetof(mail_reply_failed, failed_utc), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(mail_reply_failed, reason), .count = 1,
     .bounded = true, .low = MAIL_REPLY_FAIL_REFUSED, .high = MAIL_REPLY_FAIL_NOT_SENT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_failed, reserved), .count = 7},
};

static const ev_field mail_reply_unknown_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_reply_unknown, reply_id), .count = MAIL_ID_BYTES},
    {.name = "unknown_utc", .scalar = EV_I64, .offset = offsetof(mail_reply_unknown, unknown_utc), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(mail_reply_unknown, reason), .count = 1,
     .bounded = true, .low = MAIL_REPLY_UNK_RESTART, .high = MAIL_REPLY_UNK_LEASE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_unknown, reserved), .count = 7},
};

static const ev_field mail_reply_resolved_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_reply_resolved, reply_id), .count = MAIL_ID_BYTES},
    {.name = "far_id_hash", .scalar = EV_U8, .offset = offsetof(mail_reply_resolved, far_id_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "resolved_utc", .scalar = EV_I64, .offset = offsetof(mail_reply_resolved, resolved_utc), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mail_reply_resolved, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "resolution", .scalar = EV_U8, .offset = offsetof(mail_reply_resolved, resolution), .count = 1,
     .bounded = true, .low = MAIL_RESOLVE_SENT, .high = MAIL_RESOLVE_NOT_SENT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_resolved, reserved), .count = 3},
};

static const ev_field mail_reply_withdrawn_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_reply_withdrawn, reply_id), .count = MAIL_ID_BYTES},
    {.name = "withdrawn_utc", .scalar = EV_I64, .offset = offsetof(mail_reply_withdrawn, withdrawn_utc), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(mail_reply_withdrawn, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_withdrawn, reserved), .count = 4},
};

static const ev_field mail_reply_rejected_fields[] = {
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(mail_reply_rejected, subject), .count = MAIL_ID_BYTES},
    {.name = "detail_utc", .scalar = EV_I64, .offset = offsetof(mail_reply_rejected, detail_utc), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(mail_reply_rejected, reason), .count = 1,
     .bounded = true, .low = MAIL_REPLY_REJECT_FULL, .high = MAIL_REPLY_REJECT_RECORD_WINDOW_CLOSED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_rejected, reserved), .count = 7},
};

const ev_entry mail_reply_draft_entry = {
    .name = "mail.reply_draft", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_draft), .fields = mail_reply_draft_fields,
    .field_count = sizeof mail_reply_draft_fields / sizeof mail_reply_draft_fields[0]};

const ev_entry mail_reply_edit_entry = {
    .name = "mail.reply_edit", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_edit), .fields = mail_reply_edit_fields,
    .field_count = sizeof mail_reply_edit_fields / sizeof mail_reply_edit_fields[0]};

const ev_entry mail_reply_rewrite_entry = {
    .name = "mail.reply_rewrite", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_rewrite), .fields = mail_reply_rewrite_fields,
    .field_count = sizeof mail_reply_rewrite_fields / sizeof mail_reply_rewrite_fields[0]};

const ev_entry mail_reply_approve_entry = {
    .name = "mail.reply_approve", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_approve), .fields = mail_reply_approve_fields,
    .field_count = sizeof mail_reply_approve_fields / sizeof mail_reply_approve_fields[0]};

const ev_entry mail_reply_withdraw_entry = {
    .name = "mail.reply_withdraw", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_withdraw), .fields = mail_reply_withdraw_fields,
    .field_count = sizeof mail_reply_withdraw_fields / sizeof mail_reply_withdraw_fields[0]};

const ev_entry mail_reply_resolve_unknown_entry = {
    .name = "mail.reply_resolve_unknown", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_resolve_unknown), .fields = mail_reply_resolve_unknown_fields,
    .field_count = sizeof mail_reply_resolve_unknown_fields / sizeof mail_reply_resolve_unknown_fields[0]};

const ev_entry mail_set_answer_window_entry = {
    .name = "mail.set_answer_window", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_answer_window_set), .fields = mail_answer_window_set_fields,
    .field_count = sizeof mail_answer_window_set_fields / sizeof mail_answer_window_set_fields[0]};

const ev_entry mail_reply_drafted_entry = {
    .name = "mail.reply_drafted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_drafted), .fields = mail_reply_drafted_fields,
    .field_count = sizeof mail_reply_drafted_fields / sizeof mail_reply_drafted_fields[0]};

const ev_entry mail_reply_edited_entry = {
    .name = "mail.reply_edited", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_revised), .fields = mail_reply_revised_fields,
    .field_count = sizeof mail_reply_revised_fields / sizeof mail_reply_revised_fields[0]};

const ev_entry mail_reply_rewritten_entry = {
    .name = "mail.reply_rewritten", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_revised), .fields = mail_reply_revised_fields,
    .field_count = sizeof mail_reply_revised_fields / sizeof mail_reply_revised_fields[0]};

const ev_entry mail_reply_approved_entry = {
    .name = "mail.reply_approved", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_approved), .fields = mail_reply_approved_fields,
    .field_count = sizeof mail_reply_approved_fields / sizeof mail_reply_approved_fields[0]};

const ev_entry mail_reply_ready_entry = {
    .name = "mail.reply_ready", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_ready), .fields = mail_reply_ready_fields,
    .field_count = sizeof mail_reply_ready_fields / sizeof mail_reply_ready_fields[0]};

const ev_entry mail_reply_sent_entry = {
    .name = "mail.reply_sent", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_sent), .fields = mail_reply_sent_fields,
    .field_count = sizeof mail_reply_sent_fields / sizeof mail_reply_sent_fields[0]};

const ev_entry mail_reply_failed_entry = {
    .name = "mail.reply_failed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_failed), .fields = mail_reply_failed_fields,
    .field_count = sizeof mail_reply_failed_fields / sizeof mail_reply_failed_fields[0]};

const ev_entry mail_reply_unknown_entry = {
    .name = "mail.reply_unknown", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_unknown), .fields = mail_reply_unknown_fields,
    .field_count = sizeof mail_reply_unknown_fields / sizeof mail_reply_unknown_fields[0]};

const ev_entry mail_reply_resolved_entry = {
    .name = "mail.reply_resolved", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_resolved), .fields = mail_reply_resolved_fields,
    .field_count = sizeof mail_reply_resolved_fields / sizeof mail_reply_resolved_fields[0]};

const ev_entry mail_reply_withdrawn_entry = {
    .name = "mail.reply_withdrawn", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_withdrawn), .fields = mail_reply_withdrawn_fields,
    .field_count = sizeof mail_reply_withdrawn_fields / sizeof mail_reply_withdrawn_fields[0]};

const ev_entry mail_answer_window_set_entry = {
    .name = "mail.answer_window_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_answer_window_set), .fields = mail_answer_window_set_fields,
    .field_count = sizeof mail_answer_window_set_fields / sizeof mail_answer_window_set_fields[0]};

const ev_entry mail_reply_rejected_entry = {
    .name = "mail.reply_rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_rejected), .fields = mail_reply_rejected_fields,
    .field_count = sizeof mail_reply_rejected_fields / sizeof mail_reply_rejected_fields[0]};

static const ev_field mail_receive_window_fields[] = {
    {.name = "ext_id_hash", .scalar = EV_U8, .offset = offsetof(mail_receive_window, ext_id_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "window_closes_utc", .scalar = EV_I64, .offset = offsetof(mail_receive_window, window_closes_utc),
     .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(mail_receive_window, channel), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_receive_window, reserved), .count = 7},
};

const ev_entry mail_receive_window_entry = {
    .name = "mail.receive_window", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_receive_window), .fields = mail_receive_window_fields,
    .field_count = sizeof mail_receive_window_fields / sizeof mail_receive_window_fields[0]};
