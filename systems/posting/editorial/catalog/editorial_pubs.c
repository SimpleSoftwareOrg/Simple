#include "systems/posting/editorial/catalog/editorial_catalog.h"

static const ev_field editorial_pub_due_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_due, pub_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_due, post_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "due_utc", .scalar = EV_I64, .offset = offsetof(editorial_pub_due, due_utc), .count = 1},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_pub_due, revision), .count = 1},
    {.name = "attempt", .scalar = EV_U16, .offset = offsetof(editorial_pub_due, attempt), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_ATTEMPTS_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_pub_due, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "mode", .scalar = EV_U8, .offset = offsetof(editorial_pub_due, mode), .count = 1,
     .bounded = true, .low = EDITORIAL_MODE_API, .high = EDITORIAL_MODE_DESK},
};

static const ev_field editorial_pub_in_flight_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_in_flight, pub_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "call_seq", .scalar = EV_U64, .offset = offsetof(editorial_pub_in_flight, call_seq), .count = 1},
    {.name = "deadline_utc", .scalar = EV_I64, .offset = offsetof(editorial_pub_in_flight, deadline_utc),
     .count = 1},
    {.name = "call", .scalar = EV_U32, .offset = offsetof(editorial_pub_in_flight, call), .count = 1},
    {.name = "attempt", .scalar = EV_U16, .offset = offsetof(editorial_pub_in_flight, attempt), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_ATTEMPTS_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_pub_in_flight, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "actor", .scalar = EV_U8, .offset = offsetof(editorial_pub_in_flight, actor), .count = 1,
     .bounded = true, .low = EDITORIAL_FLIGHT_ACTOR_SYSTEM, .high = EDITORIAL_FLIGHT_ACTOR_WORKER},
};

static const ev_field editorial_pub_live_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_live, pub_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "live_utc", .scalar = EV_I64, .offset = offsetof(editorial_pub_live, live_utc), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(editorial_pub_live, person), .count = 1},
    {.name = "remote_id_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_pub_live, remote_id_bytes), .count = 1, .bounded = true, .low = 0,
     .high = EDITORIAL_REMOTE_ID_MAX},
    {.name = "url_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_pub_live, url_bytes), .count = 1, .bounded = true, .low = 0,
     .high = EDITORIAL_URL_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_pub_live, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "actor", .scalar = EV_U8, .offset = offsetof(editorial_pub_live, actor), .count = 1,
     .bounded = true, .low = EDITORIAL_PUB_ACTOR_SYSTEM, .high = EDITORIAL_PUB_ACTOR_WORKER},
    {.name = "confirmed", .scalar = EV_U8, .offset = offsetof(editorial_pub_live, confirmed), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_pub_live, reserved), .count = 5},
};

static const ev_field editorial_pub_failed_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_failed, pub_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(editorial_pub_failed, person), .count = 1},
    {.name = "http_status", .scalar = EV_U16, .offset = offsetof(editorial_pub_failed, http_status), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_HTTP_STATUS_MAX},
    {.name = "error_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_pub_failed, error_bytes), .count = 1, .bounded = true, .low = 0,
     .high = EDITORIAL_ERROR_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_pub_failed, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(editorial_pub_failed, outcome), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_OUTCOME_MAX},
    {.name = "actor", .scalar = EV_U8, .offset = offsetof(editorial_pub_failed, actor), .count = 1,
     .bounded = true, .low = EDITORIAL_PUB_ACTOR_SYSTEM, .high = EDITORIAL_PUB_ACTOR_WORKER},
    {.name = "retryable", .scalar = EV_U8, .offset = offsetof(editorial_pub_failed, retryable), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_pub_failed, reserved), .count = 4},
};

static const ev_field editorial_pub_unknown_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_unknown, pub_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "call_seq", .scalar = EV_U64, .offset = offsetof(editorial_pub_unknown, call_seq), .count = 1},
    {.name = "next_check_utc", .scalar = EV_I64, .offset = offsetof(editorial_pub_unknown, next_check_utc),
     .count = 1},
    {.name = "http_status", .scalar = EV_U16, .offset = offsetof(editorial_pub_unknown, http_status), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_HTTP_STATUS_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_pub_unknown, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(editorial_pub_unknown, reason), .count = 1,
     .bounded = true, .low = EDITORIAL_UNKNOWN_RESTART, .high = EDITORIAL_UNKNOWN_LEASE_EXPIRED},
    {.name = "checks_done", .scalar = EV_U8, .offset = offsetof(editorial_pub_unknown, checks_done), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_CHECKS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_pub_unknown, reserved), .count = 3},
};

static const ev_field editorial_pub_waits_person_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_waits_person, pub_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "call_seq", .scalar = EV_U64, .offset = offsetof(editorial_pub_waits_person, call_seq),
     .count = 1},
    {.name = "note_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_pub_waits_person, note_bytes), .count = 1, .bounded = true, .low = 0,
     .high = EDITORIAL_NOTE_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_pub_waits_person, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(editorial_pub_waits_person, reason), .count = 1,
     .bounded = true, .low = EDITORIAL_WAIT_MANUAL, .high = EDITORIAL_WAIT_DESK_CONTENT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_pub_waits_person, reserved), .count = 4},
};

const ev_entry editorial_pub_due_entry = {
    .name = "editorial.pub_due", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_pub_due),
    .fields = editorial_pub_due_fields,
    .field_count = sizeof editorial_pub_due_fields / sizeof editorial_pub_due_fields[0]};

const ev_entry editorial_pub_in_flight_entry = {
    .name = "editorial.pub_in_flight", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_pub_in_flight),
    .fields = editorial_pub_in_flight_fields,
    .field_count = sizeof editorial_pub_in_flight_fields / sizeof editorial_pub_in_flight_fields[0]};

const ev_entry editorial_pub_live_entry = {
    .name = "editorial.pub_live", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_pub_live),
    .fields = editorial_pub_live_fields,
    .field_count = sizeof editorial_pub_live_fields / sizeof editorial_pub_live_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_LIVE_TAIL_MAX};

const ev_entry editorial_pub_failed_entry = {
    .name = "editorial.pub_failed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_pub_failed),
    .fields = editorial_pub_failed_fields,
    .field_count = sizeof editorial_pub_failed_fields / sizeof editorial_pub_failed_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_ERROR_MAX};

const ev_entry editorial_pub_unknown_entry = {
    .name = "editorial.pub_unknown", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_pub_unknown),
    .fields = editorial_pub_unknown_fields,
    .field_count = sizeof editorial_pub_unknown_fields / sizeof editorial_pub_unknown_fields[0]};

const ev_entry editorial_pub_waits_person_entry = {
    .name = "editorial.pub_waits_person", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_pub_waits_person),
    .fields = editorial_pub_waits_person_fields,
    .field_count = sizeof editorial_pub_waits_person_fields / sizeof editorial_pub_waits_person_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_NOTE_MAX};
