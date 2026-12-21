#include "systems/inbox/sources/catalog/sources_catalog.h"

static const ev_field sources_poll_started_fields[] = {
    {.name = "offset", .scalar = EV_I64, .offset = offsetof(sources_poll_started, offset), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "call", .scalar = EV_U32, .offset = offsetof(sources_poll_started, call), .count = 1},
    {.name = "limit", .scalar = EV_U8, .offset = offsetof(sources_poll_started, limit), .count = 1,
     .bounded = true, .low = SOURCES_LIMIT_MIN, .high = SOURCES_LIMIT_MAX},
    {.name = "timeout_s", .scalar = EV_U8, .offset = offsetof(sources_poll_started, timeout_s), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_TIMEOUT_MAX_S},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_poll_started, reserved), .count = 2},
};

static const ev_field sources_poll_ended_fields[] = {
    {.name = "next_offset", .scalar = EV_I64, .offset = offsetof(sources_poll_ended, next_offset), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "call", .scalar = EV_U32, .offset = offsetof(sources_poll_ended, call), .count = 1},
    {.name = "retry_after_s", .scalar = EV_U32, .offset = offsetof(sources_poll_ended, retry_after_s), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_RETRY_AFTER_MAX_S},
    {.name = "updates", .scalar = EV_U16, .offset = offsetof(sources_poll_ended, updates), .count = 1},
    {.name = "accepted", .scalar = EV_U16, .offset = offsetof(sources_poll_ended, accepted), .count = 1},
    {.name = "dropped", .scalar = EV_U16, .offset = offsetof(sources_poll_ended, dropped), .count = 1},
    {.name = "no_text", .scalar = EV_U16, .offset = offsetof(sources_poll_ended, no_text), .count = 1},
    {.name = "http_status", .scalar = EV_U16, .offset = offsetof(sources_poll_ended, http_status), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_STATUS_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(sources_poll_ended, outcome), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_OUTCOME_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_poll_ended, reserved), .count = 5},
};

static const ev_field sources_offset_advanced_fields[] = {
    {.name = "offset", .scalar = EV_I64, .offset = offsetof(sources_offset_advanced, offset), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "call", .scalar = EV_U32, .offset = offsetof(sources_offset_advanced, call), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_offset_advanced, reserved), .count = 4},
};

static const ev_field sources_chat_change_fields[] = {
    {.name = "chat_hash", .scalar = EV_U8, .offset = offsetof(sources_chat_change, chat_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(sources_chat_change, channel), .count = 1,
     .bounded = true, .low = 1, .high = SOURCES_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_chat_change, reserved), .count = 7},
};

static const ev_field sources_settings_set_fields[] = {
    {.name = "period_s", .scalar = EV_U32, .offset = offsetof(sources_settings_set, period_s), .count = 1,
     .bounded = true, .low = SOURCES_PERIOD_MIN_S, .high = SOURCES_PERIOD_MAX_S},
    {.name = "timeout_s", .scalar = EV_U16, .offset = offsetof(sources_settings_set, timeout_s), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_TIMEOUT_MAX_S},
    {.name = "limit", .scalar = EV_U8, .offset = offsetof(sources_settings_set, limit), .count = 1,
     .bounded = true, .low = SOURCES_LIMIT_MIN, .high = SOURCES_LIMIT_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(sources_settings_set, channel), .count = 1,
     .bounded = true, .low = 1, .high = SOURCES_CHANNELS_MAX},
};

static const ev_field sources_stopped_fields[] = {
    {.name = "call", .scalar = EV_U32, .offset = offsetof(sources_stopped, call), .count = 1},
    {.name = "http_status", .scalar = EV_U16, .offset = offsetof(sources_stopped, http_status), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_STATUS_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(sources_stopped, reason), .count = 1,
     .bounded = true, .low = SOURCES_STOP_CONFLICT, .high = SOURCES_STOP_UNAUTHORIZED},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(sources_stopped, channel), .count = 1,
     .bounded = true, .low = 1, .high = SOURCES_CHANNELS_MAX},
};

static const ev_field sources_rejected_fields[] = {
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(sources_rejected, subject),
     .count = SOURCES_HASH_BYTES},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(sources_rejected, reason), .count = 1,
     .bounded = true, .low = SOURCES_REJECT_FULL, .high = SOURCES_REJECT_STOPPED},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(sources_rejected, channel), .count = 1,
     .bounded = true, .low = 1, .high = SOURCES_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_rejected, reserved), .count = 6},
};

static const ev_field sources_text_span_fields[] = {
    {.name = "ext_id_hash", .scalar = EV_U8, .offset = offsetof(sources_text_span, ext_id_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "text_hash", .scalar = EV_U8, .offset = offsetof(sources_text_span, text_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "blob_hash", .scalar = EV_U8, .offset = offsetof(sources_text_span, blob_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "received_utc", .scalar = EV_I64, .offset = offsetof(sources_text_span, received_utc), .count = 1},
    {.name = "offset", .scalar = EV_U32, .offset = offsetof(sources_text_span, offset), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_TEXT_BYTES_MAX},
    {.name = "raw_bytes", .scalar = EV_U32, .offset = offsetof(sources_text_span, raw_bytes), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_TEXT_BYTES_MAX},
    {.name = "text_bytes", .scalar = EV_U32, .offset = offsetof(sources_text_span, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_TEXT_BYTES_MAX},
    {.name = "in_blob", .scalar = EV_U8, .offset = offsetof(sources_text_span, in_blob), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(sources_text_span, channel), .count = 1,
     .bounded = true, .low = 1, .high = SOURCES_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_text_span, reserved), .count = 2},
};

static const ev_field sources_message_ready_fields[] = {
    {.name = "ext_id_hash", .scalar = EV_U8, .offset = offsetof(sources_message_ready, ext_id_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "thread_key_hash", .scalar = EV_U8, .offset = offsetof(sources_message_ready, thread_key_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "text_hash", .scalar = EV_U8, .offset = offsetof(sources_message_ready, text_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "sender_hash", .scalar = EV_U8, .offset = offsetof(sources_message_ready, sender_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "text_bytes", .scalar = EV_U32, .offset = offsetof(sources_message_ready, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_TEXT_BYTES_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(sources_message_ready, channel), .count = 1,
     .bounded = true, .low = 1, .high = SOURCES_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_message_ready, reserved), .count = 3},
};

const ev_entry sources_poll_started_entry = {
    .name = "sources.poll_started", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_poll_started),
    .fields = sources_poll_started_fields,
    .field_count = sizeof sources_poll_started_fields / sizeof sources_poll_started_fields[0]};

const ev_entry sources_poll_ended_entry = {
    .name = "sources.poll_ended", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_poll_ended),
    .fields = sources_poll_ended_fields,
    .field_count = sizeof sources_poll_ended_fields / sizeof sources_poll_ended_fields[0]};

const ev_entry sources_offset_advanced_entry = {
    .name = "sources.offset_advanced", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_offset_advanced),
    .fields = sources_offset_advanced_fields,
    .field_count = sizeof sources_offset_advanced_fields / sizeof sources_offset_advanced_fields[0]};

const ev_entry sources_chat_added_entry = {
    .name = "sources.chat_added", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_chat_change),
    .fields = sources_chat_change_fields,
    .field_count = sizeof sources_chat_change_fields / sizeof sources_chat_change_fields[0]};

const ev_entry sources_chat_removed_entry = {
    .name = "sources.chat_removed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_chat_change),
    .fields = sources_chat_change_fields,
    .field_count = sizeof sources_chat_change_fields / sizeof sources_chat_change_fields[0]};

const ev_entry sources_settings_set_entry = {
    .name = "sources.settings_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_settings_set),
    .fields = sources_settings_set_fields,
    .field_count = sizeof sources_settings_set_fields / sizeof sources_settings_set_fields[0]};

const ev_entry sources_stopped_entry = {
    .name = "sources.stopped", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_stopped),
    .fields = sources_stopped_fields,
    .field_count = sizeof sources_stopped_fields / sizeof sources_stopped_fields[0]};

const ev_entry sources_rejected_entry = {
    .name = "sources.rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_rejected),
    .fields = sources_rejected_fields,
    .field_count = sizeof sources_rejected_fields / sizeof sources_rejected_fields[0]};

const ev_entry sources_text_span_entry = {
    .name = "sources.text_span", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_text_span),
    .fields = sources_text_span_fields,
    .field_count = sizeof sources_text_span_fields / sizeof sources_text_span_fields[0]};

const ev_entry sources_message_ready_entry = {
    .name = "sources.message_ready", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_message_ready),
    .fields = sources_message_ready_fields,
    .field_count = sizeof sources_message_ready_fields / sizeof sources_message_ready_fields[0]};

static const ev_field sources_review_seen_fields[] = {
    {.name = "thread_key_hash", .scalar = EV_U8, .offset = offsetof(sources_review_seen, thread_key_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "ext_id_hash", .scalar = EV_U8, .offset = offsetof(sources_review_seen, ext_id_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "created_utc", .scalar = EV_I64, .offset = offsetof(sources_review_seen, created_utc), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "updated_utc", .scalar = EV_I64, .offset = offsetof(sources_review_seen, updated_utc), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "stars", .scalar = EV_U8, .offset = offsetof(sources_review_seen, stars), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_REVIEWS_STARS_MAX},
    {.name = "has_reply", .scalar = EV_U8, .offset = offsetof(sources_review_seen, has_reply), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(sources_review_seen, channel), .count = 1,
     .bounded = true, .low = 1, .high = SOURCES_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_review_seen, reserved), .count = 5},
};

static const ev_field sources_reviews_summary_fields[] = {
    {.name = "call", .scalar = EV_U32, .offset = offsetof(sources_reviews_summary, call), .count = 1},
    {.name = "total_count", .scalar = EV_U32, .offset = offsetof(sources_reviews_summary, total_count), .count = 1},
    {.name = "average_milli", .scalar = EV_U16, .offset = offsetof(sources_reviews_summary, average_milli), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_REVIEWS_RATING_MILLI_MAX},
    {.name = "has_rating", .scalar = EV_U8, .offset = offsetof(sources_reviews_summary, has_rating), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "has_total", .scalar = EV_U8, .offset = offsetof(sources_reviews_summary, has_total), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(sources_reviews_summary, channel), .count = 1,
     .bounded = true, .low = 1, .high = SOURCES_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_reviews_summary, reserved), .count = 3},
};

static const ev_field sources_reviews_stopped_fields[] = {
    {.name = "call", .scalar = EV_U32, .offset = offsetof(sources_reviews_stopped, call), .count = 1},
    {.name = "http_status", .scalar = EV_U16, .offset = offsetof(sources_reviews_stopped, http_status), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_STATUS_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(sources_reviews_stopped, reason), .count = 1,
     .bounded = true, .low = SOURCES_STOP_CONFLICT, .high = SOURCES_REVIEWS_STOP_NOT_FOUND},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(sources_reviews_stopped, channel), .count = 1,
     .bounded = true, .low = 1, .high = SOURCES_CHANNELS_MAX},
};

static const ev_field sources_reviews_settings_fields[] = {
    {.name = "period_s", .scalar = EV_U32, .offset = offsetof(sources_reviews_settings, period_s), .count = 1,
     .bounded = true, .low = SOURCES_REVIEWS_PERIOD_MIN_S, .high = SOURCES_REVIEWS_PERIOD_MAX_S},
    {.name = "cold_start_days", .scalar = EV_U16,
     .offset = offsetof(sources_reviews_settings, cold_start_days), .count = 1,
     .bounded = true, .low = SOURCES_REVIEWS_COLD_MIN_DAYS, .high = SOURCES_REVIEWS_COLD_MAX_DAYS},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(sources_reviews_settings, channel), .count = 1,
     .bounded = true, .low = 1, .high = SOURCES_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_reviews_settings, reserved), .count = 1},
};

static const ev_field sources_reviews_page_fields[] = {
    {.name = "newest_utc", .scalar = EV_I64, .offset = offsetof(sources_reviews_page, newest_utc), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "call", .scalar = EV_U32, .offset = offsetof(sources_reviews_page, call), .count = 1},
    {.name = "newest_nanos", .scalar = EV_U32, .offset = offsetof(sources_reviews_page, newest_nanos), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_REVIEWS_NANOS_MAX},
    {.name = "token_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(sources_reviews_page, token_bytes), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_REVIEWS_TOKEN_BYTES_MAX},
    {.name = "reviews_so_far", .scalar = EV_U16, .offset = offsetof(sources_reviews_page, reviews_so_far), .count = 1},
    {.name = "accepted_so_far", .scalar = EV_U16, .offset = offsetof(sources_reviews_page, accepted_so_far),
     .count = 1},
    {.name = "dropped_so_far", .scalar = EV_U16, .offset = offsetof(sources_reviews_page, dropped_so_far), .count = 1},
    {.name = "no_text_so_far", .scalar = EV_U16, .offset = offsetof(sources_reviews_page, no_text_so_far), .count = 1},
    {.name = "page_index", .scalar = EV_U8, .offset = offsetof(sources_reviews_page, page_index), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_REVIEWS_PAGES_MAX},
    {.name = "has_newest", .scalar = EV_U8, .offset = offsetof(sources_reviews_page, has_newest), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(sources_reviews_page, channel), .count = 1,
     .bounded = true, .low = 1, .high = SOURCES_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_reviews_page, reserved), .count = 3},
};

static const ev_field sources_reviews_mark_fields[] = {
    {.name = "mark_utc", .scalar = EV_I64, .offset = offsetof(sources_reviews_mark, mark_utc), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "mark_nanos", .scalar = EV_U32, .offset = offsetof(sources_reviews_mark, mark_nanos), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_REVIEWS_NANOS_MAX},
    {.name = "call", .scalar = EV_U32, .offset = offsetof(sources_reviews_mark, call), .count = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(sources_reviews_mark, channel), .count = 1,
     .bounded = true, .low = 1, .high = SOURCES_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_reviews_mark, reserved), .count = 7},
};

const ev_entry sources_review_seen_entry = {
    .name = "sources.review_seen", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_review_seen),
    .fields = sources_review_seen_fields,
    .field_count = sizeof sources_review_seen_fields / sizeof sources_review_seen_fields[0]};

const ev_entry sources_reviews_summary_entry = {
    .name = "sources.reviews_summary", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_reviews_summary),
    .fields = sources_reviews_summary_fields,
    .field_count = sizeof sources_reviews_summary_fields / sizeof sources_reviews_summary_fields[0]};

const ev_entry sources_reviews_stopped_entry = {
    .name = "sources.reviews_stopped", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_reviews_stopped),
    .fields = sources_reviews_stopped_fields,
    .field_count = sizeof sources_reviews_stopped_fields / sizeof sources_reviews_stopped_fields[0]};

const ev_entry sources_reviews_settings_entry = {
    .name = "sources.reviews_settings", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_reviews_settings),
    .fields = sources_reviews_settings_fields,
    .field_count = sizeof sources_reviews_settings_fields / sizeof sources_reviews_settings_fields[0]};

const ev_entry sources_reviews_page_entry = {
    .name = "sources.reviews_page", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_reviews_page),
    .fields = sources_reviews_page_fields,
    .field_count = sizeof sources_reviews_page_fields / sizeof sources_reviews_page_fields[0],
    .tail = EV_TAIL_TEXT,
    .tail_max_bytes = SOURCES_REVIEWS_TOKEN_BYTES_MAX};

const ev_entry sources_reviews_mark_entry = {
    .name = "sources.reviews_mark", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_reviews_mark),
    .fields = sources_reviews_mark_fields,
    .field_count = sizeof sources_reviews_mark_fields / sizeof sources_reviews_mark_fields[0]};

static const ev_field sources_hook_received_fields[] = {
    {.name = "blob_hash", .scalar = EV_U8, .offset = offsetof(sources_hook_received, blob_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "arrived_utc", .scalar = EV_I64, .offset = offsetof(sources_hook_received, arrived_utc), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "byte_count", .scalar = EV_U32, .offset = offsetof(sources_hook_received, byte_count), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_TEXT_BYTES_MAX},
    {.name = "product", .scalar = EV_U8, .offset = offsetof(sources_hook_received, product), .count = 1,
     .bounded = true, .low = SOURCES_HOOK_PRODUCT_PAGE, .high = SOURCES_HOOK_PRODUCT_INSTAGRAM},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_hook_received, reserved), .count = 3},
};

static const ev_field sources_hook_account_fields[] = {
    {.name = "account_hash", .scalar = EV_U8, .offset = offsetof(sources_hook_account, account_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "product", .scalar = EV_U8, .offset = offsetof(sources_hook_account, product), .count = 1,
     .bounded = true, .low = SOURCES_HOOK_PRODUCT_PAGE, .high = SOURCES_HOOK_PRODUCT_INSTAGRAM},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_hook_account, reserved), .count = 7},
};

static const ev_field sources_hook_settings_fields[] = {
    {.name = "dm_window_s", .scalar = EV_U32, .offset = offsetof(sources_hook_settings, dm_window_s), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_HOOK_WINDOW_MAX_S},
    {.name = "comment_window_s", .scalar = EV_U32,
     .offset = offsetof(sources_hook_settings, comment_window_s), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_HOOK_WINDOW_MAX_S},
    {.name = "account_count", .scalar = EV_U8, .role = EV_TAIL_COUNT,
     .offset = offsetof(sources_hook_settings, account_count), .count = 1,
     .bounded = true, .low = 0, .high = SOURCES_HOOK_ACCOUNTS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_hook_settings, reserved), .count = 7},
};

static const ev_field sources_hook_seen_fields[] = {
    {.name = "ext_id_hash", .scalar = EV_U8, .offset = offsetof(sources_hook_seen, ext_id_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "thread_key_hash", .scalar = EV_U8, .offset = offsetof(sources_hook_seen, thread_key_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "item_utc", .scalar = EV_I64, .offset = offsetof(sources_hook_seen, item_utc), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "window_closes_utc", .scalar = EV_I64,
     .offset = offsetof(sources_hook_seen, window_closes_utc), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(sources_hook_seen, channel), .count = 1,
     .bounded = true, .low = 1, .high = SOURCES_CHANNELS_MAX},
    {.name = "no_text", .scalar = EV_U8, .offset = offsetof(sources_hook_seen, no_text), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "edited", .scalar = EV_U8, .offset = offsetof(sources_hook_seen, edited), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_hook_seen, reserved), .count = 5},
};

static const ev_field sources_hook_ended_fields[] = {
    {.name = "blob_hash", .scalar = EV_U8, .offset = offsetof(sources_hook_ended, blob_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "accepted", .scalar = EV_U16, .offset = offsetof(sources_hook_ended, accepted), .count = 1},
    {.name = "no_text", .scalar = EV_U16, .offset = offsetof(sources_hook_ended, no_text), .count = 1},
    {.name = "malformed", .scalar = EV_U16, .offset = offsetof(sources_hook_ended, malformed), .count = 1},
    {.name = "wrong_account", .scalar = EV_U16, .offset = offsetof(sources_hook_ended, wrong_account), .count = 1},
    {.name = "echo", .scalar = EV_U16, .offset = offsetof(sources_hook_ended, echo), .count = 1},
    {.name = "own_sender", .scalar = EV_U16, .offset = offsetof(sources_hook_ended, own_sender), .count = 1},
    {.name = "removed", .scalar = EV_U16, .offset = offsetof(sources_hook_ended, removed), .count = 1},
    {.name = "duplicate", .scalar = EV_U16, .offset = offsetof(sources_hook_ended, duplicate), .count = 1},
    {.name = "cut", .scalar = EV_U16, .offset = offsetof(sources_hook_ended, cut), .count = 1},
    {.name = "product", .scalar = EV_U8, .offset = offsetof(sources_hook_ended, product), .count = 1,
     .bounded = true, .low = SOURCES_HOOK_PRODUCT_PAGE, .high = SOURCES_HOOK_PRODUCT_INSTAGRAM},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_hook_ended, reserved), .count = 5},
};

const ev_entry sources_hook_received_entry = {
    .name = "sources.hook_received", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_hook_received),
    .fields = sources_hook_received_fields,
    .field_count = sizeof sources_hook_received_fields / sizeof sources_hook_received_fields[0]};

const ev_entry sources_hook_settings_entry = {
    .name = "sources.hook_settings", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_hook_settings),
    .fields = sources_hook_settings_fields,
    .field_count = sizeof sources_hook_settings_fields / sizeof sources_hook_settings_fields[0],
    .tail = EV_TAIL_RECORDS,
    .tail_max_bytes = SOURCES_HOOK_ACCOUNTS_MAX * sizeof(sources_hook_account),
    .tail_record_bytes = sizeof(sources_hook_account),
    .tail_fields = sources_hook_account_fields,
    .tail_field_count = sizeof sources_hook_account_fields / sizeof sources_hook_account_fields[0]};

const ev_entry sources_hook_seen_entry = {
    .name = "sources.hook_seen", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_hook_seen),
    .fields = sources_hook_seen_fields,
    .field_count = sizeof sources_hook_seen_fields / sizeof sources_hook_seen_fields[0]};

const ev_entry sources_hook_ended_entry = {
    .name = "sources.hook_ended", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_hook_ended),
    .fields = sources_hook_ended_fields,
    .field_count = sizeof sources_hook_ended_fields / sizeof sources_hook_ended_fields[0]};

static const ev_field sources_message_window_fields[] = {
    {.name = "ext_id_hash", .scalar = EV_U8, .offset = offsetof(sources_message_window, ext_id_hash),
     .count = SOURCES_HASH_BYTES},
    {.name = "window_closes_utc", .scalar = EV_I64, .offset = offsetof(sources_message_window, window_closes_utc),
     .count = 1, .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(sources_message_window, channel), .count = 1,
     .bounded = true, .low = 1, .high = SOURCES_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_message_window, reserved), .count = 7},
};

const ev_entry sources_message_window_entry = {
    .name = "sources.message_window", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_message_window),
    .fields = sources_message_window_fields,
    .field_count = sizeof sources_message_window_fields / sizeof sources_message_window_fields[0]};

static const ev_field sources_reviews_target_fields[] = {
    {.name = "account", .scalar = EV_U8, .offset = offsetof(sources_reviews_target, account),
     .count = SOURCES_REVIEWS_TARGET_MAX_BYTES},
    {.name = "location", .scalar = EV_U8, .offset = offsetof(sources_reviews_target, location),
     .count = SOURCES_REVIEWS_TARGET_MAX_BYTES},
    {.name = "account_bytes", .scalar = EV_U8, .offset = offsetof(sources_reviews_target, account_bytes),
     .count = 1, .bounded = true, .low = 1, .high = SOURCES_REVIEWS_TARGET_MAX_BYTES},
    {.name = "location_bytes", .scalar = EV_U8, .offset = offsetof(sources_reviews_target, location_bytes),
     .count = 1, .bounded = true, .low = 1, .high = SOURCES_REVIEWS_TARGET_MAX_BYTES},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(sources_reviews_target, reserved), .count = 6},
};

const ev_entry sources_reviews_target_entry = {
    .name = "sources.reviews_target", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(sources_reviews_target),
    .fields = sources_reviews_target_fields,
    .field_count = sizeof sources_reviews_target_fields / sizeof sources_reviews_target_fields[0]};
