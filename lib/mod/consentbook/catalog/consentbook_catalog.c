#include "lib/mod/consentbook/catalog/consentbook_catalog.h"

static const ev_field wanted_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(consentbook_wanted, person), .count = 1},
    {.name = "person_class", .scalar = EV_U8, .offset = offsetof(consentbook_wanted, person_class), .count = 1,
     .bounded = true, .low = CONSENTBOOK_STAFF, .high = CONSENTBOOK_GUEST},
    {.name = "sorts", .scalar = EV_U8, .offset = offsetof(consentbook_wanted, sorts), .count = 1,
     .bounded = true, .low = CONSENTBOOK_USE, .high = CONSENTBOOK_USE_AND_TAPS},
    {.name = "answer", .scalar = EV_U8, .offset = offsetof(consentbook_wanted, answer), .count = 1,
     .bounded = true, .low = CONSENTBOOK_YES, .high = CONSENTBOOK_NO},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(consentbook_wanted, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "text", .scalar = EV_U8, .offset = offsetof(consentbook_wanted, text), .count = CONSENTBOOK_DIGEST_BYTES},
    {.name = "language", .scalar = EV_CHAR, .offset = offsetof(consentbook_wanted, language), .count = CONSENTBOOK_LANGUAGE_BYTES},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(consentbook_wanted, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(consentbook_wanted, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field answered_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(consentbook_answered, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person_class", .scalar = EV_U8, .offset = offsetof(consentbook_answered, person_class), .count = 1,
     .bounded = true, .low = CONSENTBOOK_STAFF, .high = CONSENTBOOK_GUEST},
    {.name = "sorts", .scalar = EV_U8, .offset = offsetof(consentbook_answered, sorts), .count = 1,
     .bounded = true, .low = CONSENTBOOK_USE, .high = CONSENTBOOK_USE_AND_TAPS},
    {.name = "answer", .scalar = EV_U8, .offset = offsetof(consentbook_answered, answer), .count = 1,
     .bounded = true, .low = CONSENTBOOK_YES, .high = CONSENTBOOK_NO},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(consentbook_answered, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "text", .scalar = EV_U8, .offset = offsetof(consentbook_answered, text), .count = CONSENTBOOK_DIGEST_BYTES},
    {.name = "language", .scalar = EV_CHAR, .offset = offsetof(consentbook_answered, language), .count = CONSENTBOOK_LANGUAGE_BYTES},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(consentbook_answered, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(consentbook_answered, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field refused_fields[] = {
    {.name = "why", .scalar = EV_U8, .offset = offsetof(consentbook_refused, why), .count = 1,
     .bounded = true, .low = CONSENTBOOK_SWITCH_OFF, .high = CONSENTBOOK_FULL},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(consentbook_refused, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(consentbook_refused, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(consentbook_refused, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_whole", .scalar = EV_U64, .offset = offsetof(consentbook_refused, spare_whole), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field switched_fields[] = {
    {.name = "checked_day", .scalar = EV_U32, .offset = offsetof(consentbook_switched, checked_day), .count = 1,
     .bounded = true, .low = 0, .high = CONSENTBOOK_DAY_LAST},
    {.name = "person_class", .scalar = EV_U8, .offset = offsetof(consentbook_switched, person_class), .count = 1,
     .bounded = true, .low = CONSENTBOOK_STAFF, .high = CONSENTBOOK_GUEST},
    {.name = "word", .scalar = EV_U8, .offset = offsetof(consentbook_switched, word), .count = 1,
     .bounded = true, .low = CONSENTBOOK_OFF, .high = CONSENTBOOK_ON},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(consentbook_switched, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "reference", .scalar = EV_U8, .offset = offsetof(consentbook_switched, reference), .count = CONSENTBOOK_DIGEST_BYTES},
    {.name = "text", .scalar = EV_U8, .offset = offsetof(consentbook_switched, text), .count = CONSENTBOOK_DIGEST_BYTES},
    {.name = "spare_whole", .scalar = EV_U64, .offset = offsetof(consentbook_switched, spare_whole), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field forgotten_fields[] = {
    {.name = "person", .scalar = EV_U32, .offset = offsetof(consentbook_forgotten, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "person_class", .scalar = EV_U8, .offset = offsetof(consentbook_forgotten, person_class), .count = 1,
     .bounded = true, .low = CONSENTBOOK_STAFF, .high = CONSENTBOOK_GUEST},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(consentbook_forgotten, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(consentbook_forgotten, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_whole", .scalar = EV_U64, .offset = offsetof(consentbook_forgotten, spare_whole), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry consentbook_wanted_entry = {
    .name = "consentbook.wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(consentbook_wanted),
    .fields = wanted_fields, .field_count = sizeof wanted_fields / sizeof wanted_fields[0]};

const ev_entry consentbook_answered_entry = {
    .name = "consentbook.answered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(consentbook_answered),
    .fields = answered_fields, .field_count = sizeof answered_fields / sizeof answered_fields[0]};

const ev_entry consentbook_refused_entry = {
    .name = "consentbook.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(consentbook_refused),
    .fields = refused_fields, .field_count = sizeof refused_fields / sizeof refused_fields[0]};

const ev_entry consentbook_switched_entry = {
    .name = "consentbook.switched", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(consentbook_switched),
    .fields = switched_fields, .field_count = sizeof switched_fields / sizeof switched_fields[0]};

const ev_entry consentbook_forgotten_entry = {
    .name = "consentbook.forgotten", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(consentbook_forgotten),
    .fields = forgotten_fields, .field_count = sizeof forgotten_fields / sizeof forgotten_fields[0]};

static const ev_entry *const consentbook_entries[] = {&consentbook_wanted_entry, &consentbook_answered_entry, &consentbook_refused_entry,
                                                      &consentbook_switched_entry, &consentbook_forgotten_entry};

const ev_catalog consentbook_library = {
    .name = "consentbook",
    .scope = EV_SCOPE_LIBRARY,
    .entries = consentbook_entries,
    .entry_count = sizeof consentbook_entries / sizeof consentbook_entries[0],
};
