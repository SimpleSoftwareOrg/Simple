#include "systems/inbox/mail/catalog/mail_catalog.h"

static const ev_field mail_recipient_blob_fields[] = {
    {.name = "thread_key_hash", .scalar = EV_U8, .offset = offsetof(mail_recipient_blob, thread_key_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "recipient_mark_hash", .scalar = EV_U8, .offset = offsetof(mail_recipient_blob, recipient_mark_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "blob_hash", .scalar = EV_U8, .offset = offsetof(mail_recipient_blob, blob_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "blob_bytes", .scalar = EV_U32, .offset = offsetof(mail_recipient_blob, blob_bytes), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_RECIPIENT_BLOB_MAX_BYTES},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(mail_recipient_blob, channel), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_recipient_blob, reserved), .count = 3},
};

static const ev_field mail_send_wanted_fields[] = {
    {.name = "send_seq", .scalar = EV_U64, .offset = offsetof(mail_send_wanted, send_seq), .count = 1},
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_send_wanted, reply_id), .count = MAIL_ID_BYTES},
    {.name = "thread_id", .scalar = EV_U8, .offset = offsetof(mail_send_wanted, thread_id), .count = MAIL_ID_BYTES},
    {.name = "recipient_blob_hash", .scalar = EV_U8, .offset = offsetof(mail_send_wanted, recipient_blob_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "text_hash", .scalar = EV_U8, .offset = offsetof(mail_send_wanted, text_hash), .count = MAIL_HASH_BYTES},
    {.name = "recipient_mark_hash", .scalar = EV_U8, .offset = offsetof(mail_send_wanted, recipient_mark_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(mail_send_wanted, revision), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "text_bytes", .scalar = EV_U32, .offset = offsetof(mail_send_wanted, text_bytes), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_TEXT_BYTES_MAX},
    {.name = "recipient_blob_bytes", .scalar = EV_U32, .offset = offsetof(mail_send_wanted, recipient_blob_bytes),
     .count = 1, .bounded = true, .low = 1, .high = MAIL_RECIPIENT_BLOB_MAX_BYTES},
    {.name = "approved_by", .scalar = EV_U32, .offset = offsetof(mail_send_wanted, approved_by), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(mail_send_wanted, channel), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_CHANNELS_MAX},
    {.name = "disclosure", .scalar = EV_U8, .offset = offsetof(mail_send_wanted, disclosure), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_send_wanted, reserved), .count = 6},
};

static const ev_field mail_recipient_blob_long_fields[] = {
    {.name = "thread_key_hash", .scalar = EV_U8, .offset = offsetof(mail_recipient_blob, thread_key_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "recipient_mark_hash", .scalar = EV_U8, .offset = offsetof(mail_recipient_blob, recipient_mark_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "blob_hash", .scalar = EV_U8, .offset = offsetof(mail_recipient_blob, blob_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "blob_bytes", .scalar = EV_U32, .offset = offsetof(mail_recipient_blob, blob_bytes), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_RECIPIENT_BLOB_LONG_MAX_BYTES},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(mail_recipient_blob, channel), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_recipient_blob, reserved), .count = 3},
};

static const ev_field mail_send_wanted_long_fields[] = {
    {.name = "send_seq", .scalar = EV_U64, .offset = offsetof(mail_send_wanted, send_seq), .count = 1},
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_send_wanted, reply_id), .count = MAIL_ID_BYTES},
    {.name = "thread_id", .scalar = EV_U8, .offset = offsetof(mail_send_wanted, thread_id), .count = MAIL_ID_BYTES},
    {.name = "recipient_blob_hash", .scalar = EV_U8, .offset = offsetof(mail_send_wanted, recipient_blob_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "text_hash", .scalar = EV_U8, .offset = offsetof(mail_send_wanted, text_hash), .count = MAIL_HASH_BYTES},
    {.name = "recipient_mark_hash", .scalar = EV_U8, .offset = offsetof(mail_send_wanted, recipient_mark_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(mail_send_wanted, revision), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "text_bytes", .scalar = EV_U32, .offset = offsetof(mail_send_wanted, text_bytes), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_TEXT_BYTES_MAX},
    {.name = "recipient_blob_bytes", .scalar = EV_U32, .offset = offsetof(mail_send_wanted, recipient_blob_bytes),
     .count = 1, .bounded = true, .low = 1, .high = MAIL_RECIPIENT_BLOB_LONG_MAX_BYTES},
    {.name = "approved_by", .scalar = EV_U32, .offset = offsetof(mail_send_wanted, approved_by), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(mail_send_wanted, channel), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_CHANNELS_MAX},
    {.name = "disclosure", .scalar = EV_U8, .offset = offsetof(mail_send_wanted, disclosure), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_send_wanted, reserved), .count = 6},
};

static const ev_field mail_send_ended_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_send_ended, reply_id), .count = MAIL_ID_BYTES},
    {.name = "far_id_hash", .scalar = EV_U8, .offset = offsetof(mail_send_ended, far_id_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "ended_utc", .scalar = EV_I64, .offset = offsetof(mail_send_ended, ended_utc), .count = 1},
    {.name = "http_status", .scalar = EV_U16, .offset = offsetof(mail_send_ended, http_status), .count = 1,
     .bounded = true, .low = 0, .high = 599},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(mail_send_ended, outcome), .count = 1,
     .bounded = true, .low = MAIL_SEND_OUTCOME_SENT, .high = MAIL_SEND_OUTCOME_UNKNOWN},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(mail_send_ended, reason), .count = 1,
     .bounded = true, .low = 0, .high = MAIL_REPLY_UNK_LEASE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_send_ended, reserved), .count = 4},
};

static const ev_field mail_send_cancel_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_send_cancel, reply_id), .count = MAIL_ID_BYTES},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(mail_send_cancel, reason), .count = 1,
     .bounded = true, .low = MAIL_CANCEL_WITHDRAWN, .high = MAIL_CANCEL_ERASED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_send_cancel, reserved), .count = 7},
};

static const ev_field mail_reply_unsupported_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_reply_unsupported, reply_id),
     .count = MAIL_ID_BYTES},
    {.name = "detail_utc", .scalar = EV_I64, .offset = offsetof(mail_reply_unsupported, detail_utc), .count = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(mail_reply_unsupported, channel), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_unsupported, reserved), .count = 7},
};

static const ev_field mail_send_refused_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_send_refused, reply_id), .count = MAIL_ID_BYTES},
    {.name = "detail_utc", .scalar = EV_I64, .offset = offsetof(mail_send_refused, detail_utc), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(mail_send_refused, reason), .count = 1,
     .bounded = true, .low = MAIL_ACTOR_REFUSE_NOT_FOUND, .high = MAIL_ACTOR_REFUSE_SWEPT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_send_refused, reserved), .count = 7},
};

const ev_entry mail_recipient_blob_entry = {
    .name = "mail.recipient_blob", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_recipient_blob), .fields = mail_recipient_blob_fields,
    .field_count = sizeof mail_recipient_blob_fields / sizeof mail_recipient_blob_fields[0]};

const ev_entry mail_send_wanted_entry = {
    .name = "mail.send_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_send_wanted), .fields = mail_send_wanted_fields,
    .field_count = sizeof mail_send_wanted_fields / sizeof mail_send_wanted_fields[0]};

const ev_entry mail_send_ended_entry = {
    .name = "mail.send_ended", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_send_ended), .fields = mail_send_ended_fields,
    .field_count = sizeof mail_send_ended_fields / sizeof mail_send_ended_fields[0]};

const ev_entry mail_send_cancel_entry = {
    .name = "mail.send_cancel", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_send_cancel), .fields = mail_send_cancel_fields,
    .field_count = sizeof mail_send_cancel_fields / sizeof mail_send_cancel_fields[0]};

const ev_entry mail_reply_unsupported_entry = {
    .name = "mail.reply_unsupported", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_unsupported), .fields = mail_reply_unsupported_fields,
    .field_count = sizeof mail_reply_unsupported_fields / sizeof mail_reply_unsupported_fields[0]};

const ev_entry mail_send_refused_entry = {
    .name = "mail.send_refused", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_send_refused), .fields = mail_send_refused_fields,
    .field_count = sizeof mail_send_refused_fields / sizeof mail_send_refused_fields[0]};

const ev_entry mail_recipient_blob_long_entry = {
    .name = "mail.recipient_blob_long", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_recipient_blob), .fields = mail_recipient_blob_long_fields,
    .field_count = sizeof mail_recipient_blob_long_fields / sizeof mail_recipient_blob_long_fields[0]};

const ev_entry mail_send_wanted_long_entry = {
    .name = "mail.send_wanted_long", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_send_wanted), .fields = mail_send_wanted_long_fields,
    .field_count = sizeof mail_send_wanted_long_fields / sizeof mail_send_wanted_long_fields[0]};

static const ev_field mail_reply_failed_too_long_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_reply_failed, reply_id), .count = MAIL_ID_BYTES},
    {.name = "failed_utc", .scalar = EV_I64, .offset = offsetof(mail_reply_failed, failed_utc), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(mail_reply_failed, reason), .count = 1,
     .bounded = true, .low = MAIL_REPLY_FAIL_TOO_LONG, .high = MAIL_REPLY_FAIL_TOO_LONG},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_failed, reserved), .count = 7},
};

const ev_entry mail_reply_failed_too_long_entry = {
    .name = "mail.reply_failed_too_long", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_failed), .fields = mail_reply_failed_too_long_fields,
    .field_count = sizeof mail_reply_failed_too_long_fields / sizeof mail_reply_failed_too_long_fields[0]};

static const ev_field mail_reply_failed_window_closed_fields[] = {
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_reply_failed, reply_id), .count = MAIL_ID_BYTES},
    {.name = "failed_utc", .scalar = EV_I64, .offset = offsetof(mail_reply_failed, failed_utc), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(mail_reply_failed, reason), .count = 1,
     .bounded = true, .low = MAIL_REPLY_FAIL_WINDOW_CLOSED, .high = MAIL_REPLY_FAIL_WINDOW_CLOSED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_reply_failed, reserved), .count = 7},
};

const ev_entry mail_reply_failed_window_closed_entry = {
    .name = "mail.reply_failed_window_closed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_reply_failed), .fields = mail_reply_failed_window_closed_fields,
    .field_count = sizeof mail_reply_failed_window_closed_fields /
                   sizeof mail_reply_failed_window_closed_fields[0]};

static const ev_field mail_send_wanted_page_fields[] = {
    {.name = "send_seq", .scalar = EV_U64, .offset = offsetof(mail_send_wanted_page, send_seq), .count = 1},
    {.name = "reply_id", .scalar = EV_U8, .offset = offsetof(mail_send_wanted_page, reply_id),
     .count = MAIL_ID_BYTES},
    {.name = "thread_id", .scalar = EV_U8, .offset = offsetof(mail_send_wanted_page, thread_id),
     .count = MAIL_ID_BYTES},
    {.name = "recipient_blob_hash", .scalar = EV_U8,
     .offset = offsetof(mail_send_wanted_page, recipient_blob_hash), .count = MAIL_HASH_BYTES},
    {.name = "text_hash", .scalar = EV_U8, .offset = offsetof(mail_send_wanted_page, text_hash),
     .count = MAIL_HASH_BYTES},
    {.name = "recipient_mark_hash", .scalar = EV_U8,
     .offset = offsetof(mail_send_wanted_page, recipient_mark_hash), .count = MAIL_HASH_BYTES},
    {.name = "window_closes_utc", .scalar = EV_I64,
     .offset = offsetof(mail_send_wanted_page, window_closes_utc), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(mail_send_wanted_page, revision), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "text_bytes", .scalar = EV_U32, .offset = offsetof(mail_send_wanted_page, text_bytes), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_TEXT_BYTES_MAX},
    {.name = "recipient_blob_bytes", .scalar = EV_U32,
     .offset = offsetof(mail_send_wanted_page, recipient_blob_bytes), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_RECIPIENT_BLOB_LONG_MAX_BYTES},
    {.name = "approved_by", .scalar = EV_U32, .offset = offsetof(mail_send_wanted_page, approved_by), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(mail_send_wanted_page, channel), .count = 1,
     .bounded = true, .low = 1, .high = MAIL_CHANNELS_MAX},
    {.name = "disclosure", .scalar = EV_U8, .offset = offsetof(mail_send_wanted_page, disclosure), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(mail_send_wanted_page, reserved), .count = 6},
};

const ev_entry mail_send_wanted_page_entry = {
    .name = "mail.send_wanted_page", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(mail_send_wanted_page), .fields = mail_send_wanted_page_fields,
    .field_count = sizeof mail_send_wanted_page_fields / sizeof mail_send_wanted_page_fields[0]};
