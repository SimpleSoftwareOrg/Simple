#include "lib/mod/looks/catalog/looks_catalog.h"

static const ev_field looks_asked_fields[] = {
    {.name = "tap", .scalar = EV_U64, .offset = offsetof(looks_asked, tap), .count = 1},
    {.name = "event", .scalar = EV_U64, .offset = offsetof(looks_asked, event), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(looks_asked, person), .count = 1},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(looks_asked, system), .count = 1,
     .bounded = true, .low = 1, .high = EV_MAX_SYSTEMS},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(looks_asked, kind), .count = 1,
     .bounded = true, .low = 0, .high = LOOKS_KIND_MOST},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(looks_asked, why), .count = 1,
     .bounded = true, .low = LOOKS_FIND, .high = LOOKS_CHECK},
    {.name = "asker_class", .scalar = EV_U8, .offset = offsetof(looks_asked, asker_class), .count = 1,
     .bounded = true, .low = LOOKS_ASKER_PERSON, .high = LOOKS_ASKER_MACHINE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(looks_asked, reserved), .count = 6},
};

static const ev_field looks_noted_fields[] = {
    {.name = "asked", .scalar = EV_U64, .offset = offsetof(looks_noted, asked), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "tap", .scalar = EV_U64, .offset = offsetof(looks_noted, tap), .count = 1},
    {.name = "event", .scalar = EV_U64, .offset = offsetof(looks_noted, event), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(looks_noted, person), .count = 1},
    {.name = "system", .scalar = EV_U16, .offset = offsetof(looks_noted, system), .count = 1,
     .bounded = true, .low = 1, .high = EV_MAX_SYSTEMS},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(looks_noted, kind), .count = 1,
     .bounded = true, .low = 0, .high = LOOKS_KIND_MOST},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(looks_noted, why), .count = 1,
     .bounded = true, .low = LOOKS_FIND, .high = LOOKS_CHECK},
    {.name = "answer", .scalar = EV_U8, .offset = offsetof(looks_noted, answer), .count = 1,
     .bounded = true, .low = LOOKS_OPENED, .high = LOOKS_REFUSED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(looks_noted, reserved), .count = 6},
};

const ev_entry looks_asked_entry = {
    .name = "looks.asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(looks_asked),
    .fields = looks_asked_fields, .field_count = sizeof looks_asked_fields / sizeof looks_asked_fields[0]};

const ev_entry looks_noted_entry = {
    .name = "looks.noted", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(looks_noted),
    .fields = looks_noted_fields, .field_count = sizeof looks_noted_fields / sizeof looks_noted_fields[0]};

static const ev_entry *const looks_entries[] = {
    &looks_asked_entry,
    &looks_noted_entry,
};

const ev_catalog looks_library = {
    .name = "looks",
    .scope = EV_SCOPE_LIBRARY,
    .entries = looks_entries,
    .entry_count = sizeof looks_entries / sizeof looks_entries[0],
};
