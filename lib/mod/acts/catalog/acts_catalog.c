#include "lib/mod/acts/catalog/acts_catalog.h"

static const ev_field acts_asked_fields[] = {
    {.name = "subject_digest", .scalar = EV_U8, .offset = offsetof(acts_asked, subject_digest), .count = ACTS_DIGEST_BYTES},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(acts_asked, until_us), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "reference", .scalar = EV_U64, .offset = offsetof(acts_asked, reference), .count = 1},
    {.name = "asker", .scalar = EV_U32, .offset = offsetof(acts_asked, asker), .count = 1},
    {.name = "whose", .scalar = EV_U32, .offset = offsetof(acts_asked, whose), .count = 1},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(acts_asked, kind), .count = 1,
     .bounded = true, .low = ACTS_NEW_VERSION, .high = ACTS_FAULT_WITHOUT_GUARD},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(acts_asked, text_bytes), .count = 1,
     .bounded = true, .low = 1, .high = ACTS_TEXT_MOST},
    {.name = "scope_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(acts_asked, scope_bytes), .count = 1,
     .bounded = true, .low = 0, .high = ACTS_SCOPE_MOST},
    {.name = "asker_class", .scalar = EV_U8, .offset = offsetof(acts_asked, asker_class), .count = 1,
     .bounded = true, .low = ACTS_ASKER_PERSON, .high = ACTS_ASKER_MACHINE},
    {.name = "asking_part", .scalar = EV_U8, .offset = offsetof(acts_asked, asking_part), .count = 1,
     .bounded = true, .low = ACTS_PART_QUESTIONS, .high = ACTS_PART_APPLICATION},
};

static const ev_field acts_agreed_fields[] = {
    {.name = "act", .scalar = EV_U64, .offset = offsetof(acts_agreed, act), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "reference", .scalar = EV_U64, .offset = offsetof(acts_agreed, reference), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(acts_agreed, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "key", .scalar = EV_U32, .offset = offsetof(acts_agreed, key), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "random_bytes", .scalar = EV_U8, .role = EV_TAIL_PART, .offset = offsetof(acts_agreed, random_bytes), .count = 1,
     .bounded = true, .low = ACTS_RANDOM_BYTES, .high = ACTS_RANDOM_BYTES},
    {.name = "asking_part", .scalar = EV_U8, .offset = offsetof(acts_agreed, asking_part), .count = 1,
     .bounded = true, .low = ACTS_PART_QUESTIONS, .high = ACTS_PART_APPLICATION},
    {.name = "device_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(acts_agreed, device_bytes), .count = 1,
     .bounded = true, .low = ACTS_DEVICE_LEAST, .high = ACTS_DEVICE_MOST},
    {.name = "client_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(acts_agreed, client_bytes), .count = 1,
     .bounded = true, .low = 1, .high = ACTS_CLIENT_MOST},
    {.name = "signature_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(acts_agreed, signature_bytes), .count = 1,
     .bounded = true, .low = ACTS_SIGNATURE_LEAST, .high = ACTS_SIGNATURE_MOST},
};

static const ev_field acts_ended_fields[] = {
    {.name = "act", .scalar = EV_U64, .offset = offsetof(acts_ended, act), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "reference", .scalar = EV_U64, .offset = offsetof(acts_ended, reference), .count = 1},
    {.name = "by_person", .scalar = EV_U32, .offset = offsetof(acts_ended, by_person), .count = 1},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(acts_ended, how), .count = 1,
     .bounded = true, .low = ACTS_REFUSED, .high = ACTS_FAILED},
    {.name = "asking_part", .scalar = EV_U8, .offset = offsetof(acts_ended, asking_part), .count = 1,
     .bounded = true, .low = ACTS_PART_QUESTIONS, .high = ACTS_PART_APPLICATION},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(acts_ended, reserved), .count = 2},
};

static const ev_field acts_accepted_fields[] = {
    {.name = "subject_digest", .scalar = EV_U8, .offset = offsetof(acts_accepted, subject_digest), .count = ACTS_DIGEST_BYTES},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(acts_accepted, until_us), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "act", .scalar = EV_U64, .offset = offsetof(acts_accepted, act), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "reference", .scalar = EV_U64, .offset = offsetof(acts_accepted, reference), .count = 1},
    {.name = "asker", .scalar = EV_U32, .offset = offsetof(acts_accepted, asker), .count = 1},
    {.name = "whose", .scalar = EV_U32, .offset = offsetof(acts_accepted, whose), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(acts_accepted, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(acts_accepted, kind), .count = 1,
     .bounded = true, .low = ACTS_NEW_VERSION, .high = ACTS_FAULT_WITHOUT_GUARD},
    {.name = "asker_class", .scalar = EV_U8, .offset = offsetof(acts_accepted, asker_class), .count = 1,
     .bounded = true, .low = ACTS_ASKER_PERSON, .high = ACTS_ASKER_MACHINE},
    {.name = "asking_part", .scalar = EV_U8, .offset = offsetof(acts_accepted, asking_part), .count = 1,
     .bounded = true, .low = ACTS_PART_QUESTIONS, .high = ACTS_PART_APPLICATION},
    {.name = "agreed", .scalar = EV_U64, .offset = offsetof(acts_accepted, agreed), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "key", .scalar = EV_U32, .offset = offsetof(acts_accepted, key), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "spare_code", .scalar = EV_U32, .offset = offsetof(acts_accepted, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field acts_not_counted_fields[] = {
    {.name = "act", .scalar = EV_U64, .offset = offsetof(acts_not_counted, act), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "reference", .scalar = EV_U64, .offset = offsetof(acts_not_counted, reference), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(acts_not_counted, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(acts_not_counted, why), .count = 1,
     .bounded = true, .low = ACTS_WHY_NO_RIGHT, .high = ACTS_WHY_NO_TIME},
    {.name = "asking_part", .scalar = EV_U8, .offset = offsetof(acts_not_counted, asking_part), .count = 1,
     .bounded = true, .low = ACTS_PART_QUESTIONS, .high = ACTS_PART_APPLICATION},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(acts_not_counted, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_number", .scalar = EV_U64, .offset = offsetof(acts_not_counted, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry acts_asked_entry = {
    .name = "acts.asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(acts_asked),
    .fields = acts_asked_fields, .field_count = sizeof acts_asked_fields / sizeof acts_asked_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = ACTS_TEXT_MOST + ACTS_SCOPE_MOST};

const ev_entry acts_agreed_entry = {
    .name = "acts.agreed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(acts_agreed),
    .fields = acts_agreed_fields, .field_count = sizeof acts_agreed_fields / sizeof acts_agreed_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = ACTS_RANDOM_BYTES + ACTS_DEVICE_MOST + ACTS_CLIENT_MOST + ACTS_SIGNATURE_MOST};

const ev_entry acts_ended_entry = {
    .name = "acts.ended", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(acts_ended),
    .fields = acts_ended_fields, .field_count = sizeof acts_ended_fields / sizeof acts_ended_fields[0]};

const ev_entry acts_accepted_entry = {
    .name = "acts.accepted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(acts_accepted),
    .fields = acts_accepted_fields, .field_count = sizeof acts_accepted_fields / sizeof acts_accepted_fields[0]};

const ev_entry acts_not_counted_entry = {
    .name = "acts.not_counted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(acts_not_counted),
    .fields = acts_not_counted_fields, .field_count = sizeof acts_not_counted_fields / sizeof acts_not_counted_fields[0]};

static const ev_entry *const acts_entries[] = {
    &acts_asked_entry,
    &acts_agreed_entry,
    &acts_ended_entry,
    &acts_accepted_entry,
    &acts_not_counted_entry,
};

const ev_catalog acts_library = {
    .name = "acts",
    .scope = EV_SCOPE_LIBRARY,
    .entries = acts_entries,
    .entry_count = sizeof acts_entries / sizeof acts_entries[0],
};
