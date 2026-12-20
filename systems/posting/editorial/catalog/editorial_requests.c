#include "systems/posting/editorial/catalog/editorial_catalog.h"

static const ev_field editorial_draft_wanted_fields[] = {
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_draft_wanted, post_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(editorial_draft_wanted, event_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "event_start_utc", .scalar = EV_I64, .offset = offsetof(editorial_draft_wanted, event_start_utc),
     .count = 1},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_draft_wanted, revision), .count = 1},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(editorial_draft_wanted, editor), .count = 1},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_draft_wanted, text_bytes), .count = 1, .bounded = true, .low = 0,
     .high = EDITORIAL_TEXT_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_draft_wanted, channel), .count = 1},
    {.name = "brand", .scalar = EV_U8, .offset = offsetof(editorial_draft_wanted, brand), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(editorial_draft_wanted, kind), .count = 1},
    {.name = "image_count", .scalar = EV_U8, .offset = offsetof(editorial_draft_wanted, image_count), .count = 1},
    {.name = "lang", .scalar = EV_CHAR, .offset = offsetof(editorial_draft_wanted, lang),
     .count = EDITORIAL_LANG_BYTES},
    {.name = "origin", .scalar = EV_U8, .offset = offsetof(editorial_draft_wanted, origin), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_draft_wanted, reserved), .count = 7},
    {.name = "source_hash", .scalar = EV_U8, .offset = offsetof(editorial_draft_wanted, source_hash),
     .count = EDITORIAL_HASH_BYTES},
    {.name = "images", .scalar = EV_CHAR, .offset = offsetof(editorial_draft_wanted, images),
     .count = EDITORIAL_IMAGES_BYTES},
    {.name = "actor", .scalar = EV_U8, .offset = offsetof(editorial_draft_wanted, actor), .count = 1},
    {.name = "actor_pad", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_draft_wanted, actor_pad), .count = 7},
};

static const ev_field editorial_approve_wanted_fields[] = {
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_approve_wanted, post_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_approve_wanted, revision), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(editorial_approve_wanted, person), .count = 1},
    {.name = "content_hash", .scalar = EV_U8, .offset = offsetof(editorial_approve_wanted, content_hash),
     .count = EDITORIAL_HASH_BYTES},
    {.name = "cut_mask", .scalar = EV_U16, .offset = offsetof(editorial_approve_wanted, cut_mask), .count = 1},
    {.name = "actor", .scalar = EV_U8, .offset = offsetof(editorial_approve_wanted, actor), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_approve_wanted, reserved), .count = 5},
};

static const ev_field editorial_note_wanted_fields[] = {
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_note_wanted, post_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_note_wanted, revision), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(editorial_note_wanted, person), .count = 1},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_note_wanted, note_bytes), .count = 1, .bounded = true, .low = 0,
     .high = EDITORIAL_NOTE_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(editorial_note_wanted, reason), .count = 1},
    {.name = "actor", .scalar = EV_U8, .offset = offsetof(editorial_note_wanted, actor), .count = 1},
    {.name = "sender", .scalar = EV_U8, .offset = offsetof(editorial_note_wanted, sender), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_note_wanted, reserved), .count = 3},
};

static const ev_field editorial_stale_wanted_fields[] = {
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_stale_wanted, post_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "cause_event_seq", .scalar = EV_U64, .offset = offsetof(editorial_stale_wanted, cause_event_seq),
     .count = 1},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_stale_wanted, revision), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(editorial_stale_wanted, reason), .count = 1},
    {.name = "actor", .scalar = EV_U8, .offset = offsetof(editorial_stale_wanted, actor), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_stale_wanted, reserved), .count = 2},
};

static const ev_field editorial_schedule_wanted_fields[] = {
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_schedule_wanted, post_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "due_utc", .scalar = EV_I64, .offset = offsetof(editorial_schedule_wanted, due_utc), .count = 1},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_schedule_wanted, revision), .count = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_schedule_wanted, channel), .count = 1},
    {.name = "actor", .scalar = EV_U8, .offset = offsetof(editorial_schedule_wanted, actor), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_schedule_wanted, reserved), .count = 2},
};

static const ev_field editorial_pub_due_wanted_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_due_wanted, pub_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_due_wanted, post_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "due_utc", .scalar = EV_I64, .offset = offsetof(editorial_pub_due_wanted, due_utc), .count = 1},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_pub_due_wanted, revision), .count = 1},
    {.name = "attempt", .scalar = EV_U16, .offset = offsetof(editorial_pub_due_wanted, attempt), .count = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_pub_due_wanted, channel), .count = 1},
    {.name = "mode", .scalar = EV_U8, .offset = offsetof(editorial_pub_due_wanted, mode), .count = 1},
    {.name = "actor", .scalar = EV_U8, .offset = offsetof(editorial_pub_due_wanted, actor), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_pub_due_wanted, reserved), .count = 7},
};

static const ev_field editorial_pub_flight_report_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_flight_report, pub_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "call_seq", .scalar = EV_U64, .offset = offsetof(editorial_pub_flight_report, call_seq), .count = 1},
    {.name = "deadline_utc", .scalar = EV_I64, .offset = offsetof(editorial_pub_flight_report, deadline_utc),
     .count = 1},
    {.name = "call", .scalar = EV_U32, .offset = offsetof(editorial_pub_flight_report, call), .count = 1},
    {.name = "attempt", .scalar = EV_U16, .offset = offsetof(editorial_pub_flight_report, attempt), .count = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_pub_flight_report, channel), .count = 1},
    {.name = "actor", .scalar = EV_U8, .offset = offsetof(editorial_pub_flight_report, actor), .count = 1},
    {.name = "sender", .scalar = EV_U8, .offset = offsetof(editorial_pub_flight_report, sender), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_pub_flight_report, reserved), .count = 7},
};

static const ev_field editorial_pub_live_report_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_live_report, pub_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "live_utc", .scalar = EV_I64, .offset = offsetof(editorial_pub_live_report, live_utc), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(editorial_pub_live_report, person), .count = 1},
    {.name = "remote_id_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_pub_live_report, remote_id_bytes), .count = 1, .bounded = true, .low = 0,
     .high = EDITORIAL_REMOTE_ID_MAX},
    {.name = "url_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_pub_live_report, url_bytes), .count = 1, .bounded = true, .low = 0,
     .high = EDITORIAL_URL_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_pub_live_report, channel), .count = 1},
    {.name = "actor", .scalar = EV_U8, .offset = offsetof(editorial_pub_live_report, actor), .count = 1},
    {.name = "confirmed", .scalar = EV_U8, .offset = offsetof(editorial_pub_live_report, confirmed), .count = 1},
    {.name = "sender", .scalar = EV_U8, .offset = offsetof(editorial_pub_live_report, sender), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_pub_live_report, reserved), .count = 4},
};

static const ev_field editorial_pub_failed_report_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_failed_report, pub_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(editorial_pub_failed_report, person), .count = 1},
    {.name = "http_status", .scalar = EV_U16, .offset = offsetof(editorial_pub_failed_report, http_status),
     .count = 1},
    {.name = "error_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_pub_failed_report, error_bytes), .count = 1, .bounded = true, .low = 0,
     .high = EDITORIAL_ERROR_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_pub_failed_report, channel), .count = 1},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(editorial_pub_failed_report, outcome), .count = 1},
    {.name = "actor", .scalar = EV_U8, .offset = offsetof(editorial_pub_failed_report, actor), .count = 1},
    {.name = "retryable", .scalar = EV_U8, .offset = offsetof(editorial_pub_failed_report, retryable), .count = 1},
    {.name = "sender", .scalar = EV_U8, .offset = offsetof(editorial_pub_failed_report, sender), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_pub_failed_report, reserved), .count = 3},
};

static const ev_field editorial_pub_unknown_report_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_unknown_report, pub_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "call_seq", .scalar = EV_U64, .offset = offsetof(editorial_pub_unknown_report, call_seq), .count = 1},
    {.name = "next_check_utc", .scalar = EV_I64, .offset = offsetof(editorial_pub_unknown_report, next_check_utc),
     .count = 1},
    {.name = "http_status", .scalar = EV_U16, .offset = offsetof(editorial_pub_unknown_report, http_status),
     .count = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_pub_unknown_report, channel), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(editorial_pub_unknown_report, reason), .count = 1},
    {.name = "checks_done", .scalar = EV_U8, .offset = offsetof(editorial_pub_unknown_report, checks_done),
     .count = 1},
    {.name = "sender", .scalar = EV_U8, .offset = offsetof(editorial_pub_unknown_report, sender), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_pub_unknown_report, reserved), .count = 2},
};

static const ev_field editorial_pub_wait_report_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_wait_report, pub_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "call_seq", .scalar = EV_U64, .offset = offsetof(editorial_pub_wait_report, call_seq), .count = 1},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_pub_wait_report, note_bytes), .count = 1, .bounded = true, .low = 0,
     .high = EDITORIAL_NOTE_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_pub_wait_report, channel), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(editorial_pub_wait_report, reason), .count = 1},
    {.name = "sender", .scalar = EV_U8, .offset = offsetof(editorial_pub_wait_report, sender), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_pub_wait_report, reserved), .count = 3},
};

const ev_entry editorial_draft_wanted_entry = {
    .name = "editorial.draft_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_draft_wanted),
    .fields = editorial_draft_wanted_fields,
    .field_count = sizeof editorial_draft_wanted_fields / sizeof editorial_draft_wanted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_TEXT_MAX};

const ev_entry editorial_edit_wanted_entry = {
    .name = "editorial.edit_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_draft_wanted),
    .fields = editorial_draft_wanted_fields,
    .field_count = sizeof editorial_draft_wanted_fields / sizeof editorial_draft_wanted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_TEXT_MAX};

const ev_entry editorial_approve_wanted_entry = {
    .name = "editorial.approve_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_approve_wanted),
    .fields = editorial_approve_wanted_fields,
    .field_count = sizeof editorial_approve_wanted_fields / sizeof editorial_approve_wanted_fields[0]};

const ev_entry editorial_reject_wanted_entry = {
    .name = "editorial.reject_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_note_wanted),
    .fields = editorial_note_wanted_fields,
    .field_count = sizeof editorial_note_wanted_fields / sizeof editorial_note_wanted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_NOTE_MAX};

const ev_entry editorial_withdraw_wanted_entry = {
    .name = "editorial.withdraw_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_note_wanted),
    .fields = editorial_note_wanted_fields,
    .field_count = sizeof editorial_note_wanted_fields / sizeof editorial_note_wanted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_NOTE_MAX};

const ev_entry editorial_stale_wanted_entry = {
    .name = "editorial.stale_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_stale_wanted),
    .fields = editorial_stale_wanted_fields,
    .field_count = sizeof editorial_stale_wanted_fields / sizeof editorial_stale_wanted_fields[0]};

const ev_entry editorial_schedule_wanted_entry = {
    .name = "editorial.schedule_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_schedule_wanted),
    .fields = editorial_schedule_wanted_fields,
    .field_count = sizeof editorial_schedule_wanted_fields / sizeof editorial_schedule_wanted_fields[0]};

const ev_entry editorial_pub_due_wanted_entry = {
    .name = "editorial.pub_due_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_pub_due_wanted),
    .fields = editorial_pub_due_wanted_fields,
    .field_count = sizeof editorial_pub_due_wanted_fields / sizeof editorial_pub_due_wanted_fields[0]};

const ev_entry editorial_pub_flight_report_entry = {
    .name = "editorial.pub_flight_report", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_pub_flight_report),
    .fields = editorial_pub_flight_report_fields,
    .field_count = sizeof editorial_pub_flight_report_fields / sizeof editorial_pub_flight_report_fields[0]};

const ev_entry editorial_pub_live_report_entry = {
    .name = "editorial.pub_live_report", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_pub_live_report),
    .fields = editorial_pub_live_report_fields,
    .field_count = sizeof editorial_pub_live_report_fields / sizeof editorial_pub_live_report_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_LIVE_TAIL_MAX};

const ev_entry editorial_pub_failed_report_entry = {
    .name = "editorial.pub_failed_report", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_pub_failed_report),
    .fields = editorial_pub_failed_report_fields,
    .field_count = sizeof editorial_pub_failed_report_fields / sizeof editorial_pub_failed_report_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_ERROR_MAX};

const ev_entry editorial_pub_unknown_report_entry = {
    .name = "editorial.pub_unknown_report", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_pub_unknown_report),
    .fields = editorial_pub_unknown_report_fields,
    .field_count = sizeof editorial_pub_unknown_report_fields / sizeof editorial_pub_unknown_report_fields[0]};

const ev_entry editorial_pub_wait_report_entry = {
    .name = "editorial.pub_wait_report", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_pub_wait_report),
    .fields = editorial_pub_wait_report_fields,
    .field_count = sizeof editorial_pub_wait_report_fields / sizeof editorial_pub_wait_report_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_NOTE_MAX};

const ev_entry editorial_schedule_checked_entry = {
    .name = "editorial.schedule_checked", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_schedule_wanted),
    .fields = editorial_schedule_wanted_fields,
    .field_count = sizeof editorial_schedule_wanted_fields / sizeof editorial_schedule_wanted_fields[0]};

const ev_entry editorial_pub_due_checked_entry = {
    .name = "editorial.pub_due_checked", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_pub_due_wanted),
    .fields = editorial_pub_due_wanted_fields,
    .field_count = sizeof editorial_pub_due_wanted_fields / sizeof editorial_pub_due_wanted_fields[0]};
