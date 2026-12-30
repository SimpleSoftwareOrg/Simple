#include "lib/mod/press/catalog/press_catalog.h"

static const ev_field press_asked_fields[] = {
    {.name = "number", .scalar = EV_U8, .offset = offsetof(press_asked, number), .count = PRESS_NUMBER_BYTES},
    {.name = "shown", .scalar = EV_U8, .offset = offsetof(press_asked, shown), .count = PRESS_SHOWN_BYTES},
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(press_asked, conn), .count = 1},
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(press_asked, starts), .count = 1,
     .bounded = true, .low = 1, .high = PRESS_STARTS_MAX},
    {.name = "page", .scalar = EV_U64, .offset = offsetof(press_asked, page), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(press_asked, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "project", .scalar = EV_U32, .offset = offsetof(press_asked, project), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "args_bytes", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(press_asked, args_bytes),
     .count = 1, .bounded = true, .low = 0, .high = PRESS_ARGS_MAX},
    {.name = "family", .scalar = EV_U16, .offset = offsetof(press_asked, family), .count = 1,
     .bounded = true, .low = 1, .high = PRESS_FAMILY_MAX},
    {.name = "action", .scalar = EV_U16, .offset = offsetof(press_asked, action), .count = 1,
     .bounded = true, .low = 1, .high = PRESS_ACTION_MAX},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(press_asked, kind), .count = 1,
     .bounded = true, .low = PRESS_KIND_ASKED, .high = PRESS_KIND_AT_ONCE},
    {.name = "signin", .scalar = EV_U8, .offset = offsetof(press_asked, signin), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(press_asked, reserved),
     .count = PRESS_ASKED_RESERVED_BYTES},
    {.name = "build", .scalar = EV_U32, .offset = offsetof(press_asked, build), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
};

static const ev_field press_answered_fields[] = {
    {.name = "number", .scalar = EV_U8, .offset = offsetof(press_answered, number), .count = PRESS_NUMBER_BYTES},
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(press_answered, conn), .count = 1},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(press_answered, outcome), .count = 1,
     .bounded = true, .low = PRESS_OUTCOME_DONE, .high = PRESS_OUTCOME_WAITS},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(press_answered, reason), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(press_answered, reserved),
     .count = PRESS_ANSWERED_RESERVED_BYTES},
};

const ev_entry press_asked_entry = {
    .name = "press.asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(press_asked),
    .fields = press_asked_fields, .field_count = sizeof press_asked_fields / sizeof press_asked_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PRESS_ARGS_MAX};

const ev_entry press_answered_entry = {
    .name = "press.answered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(press_answered),
    .fields = press_answered_fields, .field_count = sizeof press_answered_fields / sizeof press_answered_fields[0],
    .tail = EV_TAIL_NONE, .tail_max_bytes = 0};

static const ev_entry *const press_entries[] = {
    &press_asked_entry,
    &press_answered_entry,
};

const ev_catalog press_library = {
    .name = "press",
    .scope = EV_SCOPE_LIBRARY,
    .entries = press_entries,
    .entry_count = sizeof press_entries / sizeof press_entries[0],
};
