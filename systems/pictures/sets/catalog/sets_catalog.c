#include "systems/pictures/sets/catalog/sets_catalog.h"

static const ev_field sets_attached_fields[] = {
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(sets_attached, subject), .count = SETS_SUBJECT_BYTES},
    {.name = "inputs", .scalar = EV_U8, .offset = offsetof(sets_attached, inputs), .count = SETS_HASH_BYTES},
    {.name = "hash", .scalar = EV_U8, .offset = offsetof(sets_attached, hash), .count = SETS_HASH_BYTES},
    {.name = "small", .scalar = EV_U8, .offset = offsetof(sets_attached, small), .count = SETS_HASH_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(sets_attached, person), .count = 1},
    {.name = "bytes", .scalar = EV_U32, .offset = offsetof(sets_attached, bytes), .count = 1,
     .bounded = true, .low = 1, .high = SETS_PICTURE_MAX},
    {.name = "small_bytes", .scalar = EV_U32, .offset = offsetof(sets_attached, small_bytes), .count = 1,
     .bounded = true, .low = 1, .high = SETS_SMALL_MAX},
    {.name = "subject_kind", .scalar = EV_U8, .offset = offsetof(sets_attached, subject_kind), .count = 1,
     .bounded = true, .low = SETS_SUBJECT_NIGHT, .high = SETS_SUBJECT_MONTH},
    {.name = "size", .scalar = EV_U8, .offset = offsetof(sets_attached, size), .count = 1,
     .bounded = true, .low = SETS_SIZE_LANDSCAPE, .high = SETS_SIZE_COVER},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(sets_attached, source), .count = 1,
     .bounded = true, .low = SETS_SOURCE_OWN, .high = SETS_SOURCE_MADE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(sets_attached, reserved), .count = 1},
};

static const ev_field sets_ok_given_fields[] = {
    {.name = "number", .scalar = EV_U32, .offset = offsetof(sets_ok_given, number), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(sets_ok_given, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "set_count", .scalar = EV_U8, .role = EV_TAIL_COUNT, .offset = offsetof(sets_ok_given, set_count), .count = 1,
     .bounded = true, .low = 1, .high = SETS_OK_SETS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(sets_ok_given, reserved), .count = SETS_OK_GIVEN_RESERVED},
};

static const ev_field sets_ok_record_fields[] = {
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(sets_ok_record, subject), .count = SETS_SUBJECT_BYTES},
    {.name = "facts", .scalar = EV_U8, .offset = offsetof(sets_ok_record, facts), .count = SETS_HASH_BYTES},
    {.name = "hashes", .scalar = EV_U8, .offset = offsetof(sets_ok_record, hashes), .count = SETS_OK_HASHES_BYTES},
    {.name = "subject_kind", .scalar = EV_U8, .offset = offsetof(sets_ok_record, subject_kind), .count = 1,
     .bounded = true, .low = SETS_SUBJECT_NIGHT, .high = SETS_SUBJECT_MONTH},
    {.name = "size_count", .scalar = EV_U8, .offset = offsetof(sets_ok_record, size_count), .count = 1,
     .bounded = true, .low = 1, .high = SETS_OK_SIZES_MAX},
    {.name = "sizes", .scalar = EV_U8, .offset = offsetof(sets_ok_record, sizes), .count = SETS_OK_SIZES_MAX,
     .bounded = true, .low = SETS_SIZE_NONE, .high = SETS_SIZE_COVER},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(sets_ok_record, reserved), .count = SETS_OK_RECORD_RESERVED},
};

static const ev_field sets_ok_taken_back_fields[] = {
    {.name = "number", .scalar = EV_U32, .offset = offsetof(sets_ok_taken_back, number), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(sets_ok_taken_back, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
};

static const ev_field sets_note_set_fields[] = {
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(sets_note_set, subject), .count = SETS_SUBJECT_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(sets_note_set, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(sets_note_set, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = SETS_NOTE_MAX},
    {.name = "subject_kind", .scalar = EV_U8, .offset = offsetof(sets_note_set, subject_kind), .count = 1,
     .bounded = true, .low = SETS_SUBJECT_NIGHT, .high = SETS_SUBJECT_MONTH},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(sets_note_set, reserved), .count = 1},
};

static const ev_field sets_size_waived_fields[] = {
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(sets_size_waived, subject), .count = SETS_SUBJECT_BYTES},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(sets_size_waived, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "subject_kind", .scalar = EV_U8, .offset = offsetof(sets_size_waived, subject_kind), .count = 1,
     .bounded = true, .low = SETS_SUBJECT_NIGHT, .high = SETS_SUBJECT_MONTH},
    {.name = "size", .scalar = EV_U8, .offset = offsetof(sets_size_waived, size), .count = 1,
     .bounded = true, .low = SETS_SIZE_LANDSCAPE, .high = SETS_SIZE_COVER},
    {.name = "waived", .scalar = EV_U8, .offset = offsetof(sets_size_waived, waived), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(sets_size_waived, reserved), .count = 1},
};

const ev_entry sets_attached_entry = {
    .name = "sets.attached", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(sets_attached),
    .fields = sets_attached_fields, .field_count = sizeof sets_attached_fields / sizeof sets_attached_fields[0]};

const ev_entry sets_ok_given_entry = {
    .name = "sets.ok_given", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(sets_ok_given),
    .fields = sets_ok_given_fields, .field_count = sizeof sets_ok_given_fields / sizeof sets_ok_given_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = SETS_OK_SETS_MAX * SETS_OK_RECORD_BYTES, .tail_record_bytes = sizeof(sets_ok_record),
    .tail_fields = sets_ok_record_fields, .tail_field_count = sizeof sets_ok_record_fields / sizeof sets_ok_record_fields[0]};

const ev_entry sets_ok_taken_back_entry = {
    .name = "sets.ok_taken_back", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(sets_ok_taken_back),
    .fields = sets_ok_taken_back_fields, .field_count = sizeof sets_ok_taken_back_fields / sizeof sets_ok_taken_back_fields[0]};

const ev_entry sets_note_set_entry = {
    .name = "sets.note_set", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(sets_note_set),
    .fields = sets_note_set_fields, .field_count = sizeof sets_note_set_fields / sizeof sets_note_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = SETS_NOTE_MAX};

const ev_entry sets_size_waived_entry = {
    .name = "sets.size_waived", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(sets_size_waived),
    .fields = sets_size_waived_fields, .field_count = sizeof sets_size_waived_fields / sizeof sets_size_waived_fields[0]};

static const ev_entry *const sets_entries[] = {
    &sets_attached_entry,
    &sets_ok_given_entry,
    &sets_ok_taken_back_entry,
    &sets_note_set_entry,
    &sets_size_waived_entry,
    &clock_tick_entry,
    &clock_wake_entry,
    &page_asked_entry,
    &page_answered_entry,
};

static const ev_catalog *const sets_libraries[] = {&clock_library, &page_library};

const ev_catalog sets_catalog = {
    .name = "pictures.sets",
    .scope = SETS_SCOPE,
    .entries = sets_entries,
    .entry_count = sizeof sets_entries / sizeof sets_entries[0],
    .libraries = sets_libraries,
    .library_count = sizeof sets_libraries / sizeof sets_libraries[0],
};
