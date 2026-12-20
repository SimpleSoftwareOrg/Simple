#include "systems/posting/editorial/catalog/editorial_catalog.h"

static const ev_field editorial_post_drafted_fields[] = {
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_post_drafted, post_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(editorial_post_drafted, event_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "event_start_utc", .scalar = EV_I64, .offset = offsetof(editorial_post_drafted, event_start_utc),
     .count = 1},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_post_drafted, revision), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "editor", .scalar = EV_U32, .offset = offsetof(editorial_post_drafted, editor), .count = 1},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_post_drafted, text_bytes), .count = 1, .bounded = true, .low = 0,
     .high = EDITORIAL_TEXT_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_post_drafted, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "brand", .scalar = EV_U8, .offset = offsetof(editorial_post_drafted, brand), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_BRANDS_MAX},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(editorial_post_drafted, kind), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_KIND_MAX},
    {.name = "image_count", .scalar = EV_U8, .offset = offsetof(editorial_post_drafted, image_count), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_IMAGES_MAX},
    {.name = "lang", .scalar = EV_CHAR, .offset = offsetof(editorial_post_drafted, lang),
     .count = EDITORIAL_LANG_BYTES},
    {.name = "origin", .scalar = EV_U8, .offset = offsetof(editorial_post_drafted, origin), .count = 1,
     .bounded = true, .low = EDITORIAL_ORIGIN_SYSTEM, .high = EDITORIAL_ORIGIN_PERSON},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_post_drafted, reserved), .count = 7},
    {.name = "source_hash", .scalar = EV_U8, .offset = offsetof(editorial_post_drafted, source_hash),
     .count = EDITORIAL_HASH_BYTES},
    {.name = "images", .scalar = EV_CHAR, .offset = offsetof(editorial_post_drafted, images),
     .count = EDITORIAL_IMAGES_BYTES},
};

static const ev_field editorial_post_stale_fields[] = {
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_post_stale, post_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "cause_event_seq", .scalar = EV_U64, .offset = offsetof(editorial_post_stale, cause_event_seq),
     .count = 1},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_post_stale, revision), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(editorial_post_stale, reason), .count = 1,
     .bounded = true, .low = EDITORIAL_STALE_EVENT_CHANGED, .high = EDITORIAL_STALE_CHANNEL_DISABLED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_post_stale, reserved), .count = 3},
};

static const ev_field editorial_post_approved_fields[] = {
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_post_approved, post_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_post_approved, revision), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(editorial_post_approved, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "content_hash", .scalar = EV_U8, .offset = offsetof(editorial_post_approved, content_hash),
     .count = EDITORIAL_HASH_BYTES},
};

static const ev_field editorial_post_scheduled_fields[] = {
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_post_scheduled, post_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "due_utc", .scalar = EV_I64, .offset = offsetof(editorial_post_scheduled, due_utc), .count = 1},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_post_scheduled, revision), .count = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_post_scheduled, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_post_scheduled, reserved), .count = 3},
};

static const ev_field editorial_post_rejected_fields[] = {
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_post_rejected, post_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_post_rejected, revision), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(editorial_post_rejected, person), .count = 1},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_post_rejected, note_bytes), .count = 1, .bounded = true, .low = 0,
     .high = EDITORIAL_NOTE_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(editorial_post_rejected, reason), .count = 1,
     .bounded = true, .low = EDITORIAL_POST_REJECT_DECLINED, .high = EDITORIAL_POST_REJECT_CADENCE_LIMIT},
    {.name = "actor", .scalar = EV_U8, .offset = offsetof(editorial_post_rejected, actor), .count = 1,
     .bounded = true, .low = EDITORIAL_ORIGIN_SYSTEM, .high = EDITORIAL_ORIGIN_PERSON},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_post_rejected, reserved), .count = 4},
};

static const ev_field editorial_post_withdrawn_fields[] = {
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_post_withdrawn, post_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_post_withdrawn, revision), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(editorial_post_withdrawn, person), .count = 1},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_post_withdrawn, note_bytes), .count = 1, .bounded = true, .low = 0,
     .high = EDITORIAL_NOTE_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(editorial_post_withdrawn, reason), .count = 1,
     .bounded = true, .low = EDITORIAL_WITHDRAW_PERSON, .high = EDITORIAL_WITHDRAW_SUPERSEDED},
    {.name = "actor", .scalar = EV_U8, .offset = offsetof(editorial_post_withdrawn, actor), .count = 1,
     .bounded = true, .low = EDITORIAL_ORIGIN_SYSTEM, .high = EDITORIAL_ORIGIN_PERSON},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_post_withdrawn, reserved), .count = 4},
};

const ev_entry editorial_post_drafted_entry = {
    .name = "editorial.post_drafted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_post_drafted),
    .fields = editorial_post_drafted_fields,
    .field_count = sizeof editorial_post_drafted_fields / sizeof editorial_post_drafted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_TEXT_MAX};

const ev_entry editorial_post_stale_entry = {
    .name = "editorial.post_stale", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_post_stale),
    .fields = editorial_post_stale_fields,
    .field_count = sizeof editorial_post_stale_fields / sizeof editorial_post_stale_fields[0]};

const ev_entry editorial_post_approved_entry = {
    .name = "editorial.post_approved", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_post_approved),
    .fields = editorial_post_approved_fields,
    .field_count = sizeof editorial_post_approved_fields / sizeof editorial_post_approved_fields[0]};

const ev_entry editorial_post_scheduled_entry = {
    .name = "editorial.post_scheduled", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_post_scheduled),
    .fields = editorial_post_scheduled_fields,
    .field_count = sizeof editorial_post_scheduled_fields / sizeof editorial_post_scheduled_fields[0]};

const ev_entry editorial_post_rejected_entry = {
    .name = "editorial.post_rejected", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_post_rejected),
    .fields = editorial_post_rejected_fields,
    .field_count = sizeof editorial_post_rejected_fields / sizeof editorial_post_rejected_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_NOTE_MAX};

const ev_entry editorial_post_withdrawn_entry = {
    .name = "editorial.post_withdrawn", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_post_withdrawn),
    .fields = editorial_post_withdrawn_fields,
    .field_count = sizeof editorial_post_withdrawn_fields / sizeof editorial_post_withdrawn_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_NOTE_MAX};
