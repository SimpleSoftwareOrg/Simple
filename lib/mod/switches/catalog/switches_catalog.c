#include "lib/mod/switches/catalog/switches_catalog.h"

static const ev_field switches_row_fields[] = {
    {.name = "name", .scalar = EV_CHAR, .offset = offsetof(switches_row, name), .count = SWITCHES_NAME_MOST},
    {.name = "about", .scalar = EV_CHAR, .offset = offsetof(switches_row, about), .count = SWITCHES_ABOUT_MOST},
    {.name = "name_bytes", .scalar = EV_U16, .offset = offsetof(switches_row, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = SWITCHES_NAME_MOST},
    {.name = "about_bytes", .scalar = EV_U16, .offset = offsetof(switches_row, about_bytes), .count = 1,
     .bounded = true, .low = 1, .high = SWITCHES_ABOUT_MOST},
    {.name = "starts", .scalar = EV_U8, .offset = offsetof(switches_row, starts), .count = 1,
     .bounded = true, .low = SWITCHES_STARTS_OFF, .high = SWITCHES_STARTS_ON},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(switches_row, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(switches_row, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field switches_declared_fields[] = {
    {.name = "count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(switches_declared, count), .count = 1,
     .bounded = true, .low = 0, .high = SWITCHES_MOST},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(switches_declared, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(switches_declared, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field switches_set_fields[] = {
    {.name = "question", .scalar = EV_U64, .offset = offsetof(switches_set, question), .count = 1},
    {.name = "customer", .scalar = EV_U64, .offset = offsetof(switches_set, customer), .count = 1},
    {.name = "set_by", .scalar = EV_U32, .offset = offsetof(switches_set, set_by), .count = 1},
    {.name = "value", .scalar = EV_U32, .offset = offsetof(switches_set, value), .count = 1},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(switches_set, state), .count = 1,
     .bounded = true, .low = SWITCHES_OFF, .high = SWITCHES_ALL},
    {.name = "property", .scalar = EV_U8, .offset = offsetof(switches_set, property), .count = 1,
     .bounded = true, .low = 0, .high = SWITCHES_PROPERTY_LAST},
    {.name = "name_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(switches_set, name_bytes), .count = 1,
     .bounded = true, .low = 1, .high = SWITCHES_NAME_MOST},
    {.name = "after_order", .scalar = EV_U32, .offset = offsetof(switches_set, after_order), .count = 1},
    {.name = "reason", .scalar = EV_U16, .offset = offsetof(switches_set, reason), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(switches_set, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_number", .scalar = EV_U32, .offset = offsetof(switches_set, spare_number), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry switches_declared_entry = {
    .name = "switches.declared", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(switches_declared),
    .fields = switches_declared_fields, .field_count = sizeof switches_declared_fields / sizeof switches_declared_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = SWITCHES_MOST * sizeof(switches_row), .tail_record_bytes = sizeof(switches_row),
    .tail_fields = switches_row_fields, .tail_field_count = sizeof switches_row_fields / sizeof switches_row_fields[0]};

const ev_entry switches_set_entry = {
    .name = "switches.set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(switches_set),
    .fields = switches_set_fields, .field_count = sizeof switches_set_fields / sizeof switches_set_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = SWITCHES_NAME_MOST};

static const ev_entry *const switches_entries[] = {&switches_declared_entry, &switches_set_entry};

const ev_catalog switches_library = {
    .name = "switches",
    .scope = EV_SCOPE_LIBRARY,
    .entries = switches_entries,
    .entry_count = sizeof switches_entries / sizeof switches_entries[0],
};
