#include "lib/mod/line/catalog/line_catalog.h"

static const ev_field line_opened_fields[] = {
    {.name = "heard", .scalar = EV_U64, .offset = offsetof(line_opened, heard), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "connection", .scalar = EV_U32, .offset = offsetof(line_opened, connection), .count = 1,
     .bounded = true, .low = 1, .high = LINE_CONNECTIONS},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(line_opened, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field line_text_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(line_text, number), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "connection", .scalar = EV_U32, .offset = offsetof(line_text, connection), .count = 1,
     .bounded = true, .low = 1, .high = LINE_CONNECTIONS},
    {.name = "length", .scalar = EV_U32, .role = EV_TAIL_PART, .offset = offsetof(line_text, length), .count = 1,
     .bounded = true, .low = 0, .high = LINE_TEXT_MOST},
    {.name = "form", .scalar = EV_U8, .offset = offsetof(line_text, form), .count = 1,
     .bounded = true, .low = LINE_FORM_PLAIN, .high = LINE_FORM_PLAIN},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(line_text, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(line_text, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(line_text, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field line_closed_fields[] = {
    {.name = "connection", .scalar = EV_U32, .offset = offsetof(line_closed, connection), .count = 1,
     .bounded = true, .low = 1, .high = LINE_CONNECTIONS},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(line_closed, reason), .count = 1,
     .bounded = true, .low = LINE_CLOSED_GONE, .high = LINE_CLOSED_REPLACED},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(line_closed, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(line_closed, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field line_taken_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(line_taken, number), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "connection", .scalar = EV_U32, .offset = offsetof(line_taken, connection), .count = 1,
     .bounded = true, .low = 1, .high = LINE_CONNECTIONS},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(line_taken, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field line_refused_fields[] = {
    {.name = "number", .scalar = EV_U64, .offset = offsetof(line_refused, number), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "connection", .scalar = EV_U32, .offset = offsetof(line_refused, connection), .count = 1,
     .bounded = true, .low = 1, .high = LINE_CONNECTIONS},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(line_refused, reason), .count = 1,
     .bounded = true, .low = LINE_REFUSED_FULL, .high = LINE_REFUSED_NUMBER},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(line_refused, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare_code", .scalar = EV_U16, .offset = offsetof(line_refused, spare_code), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry line_opened_entry = {
    .name = "line.opened", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(line_opened),
    .fields = line_opened_fields, .field_count = sizeof line_opened_fields / sizeof line_opened_fields[0]};

const ev_entry line_in_entry = {
    .name = "line.in", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(line_text),
    .fields = line_text_fields, .field_count = sizeof line_text_fields / sizeof line_text_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = LINE_TEXT_MOST};

const ev_entry line_out_entry = {
    .name = "line.out", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(line_text),
    .fields = line_text_fields, .field_count = sizeof line_text_fields / sizeof line_text_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = LINE_TEXT_MOST};

const ev_entry line_closed_entry = {
    .name = "line.closed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(line_closed),
    .fields = line_closed_fields, .field_count = sizeof line_closed_fields / sizeof line_closed_fields[0]};

const ev_entry line_taken_entry = {
    .name = "line.taken", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(line_taken),
    .fields = line_taken_fields, .field_count = sizeof line_taken_fields / sizeof line_taken_fields[0]};

const ev_entry line_refused_entry = {
    .name = "line.refused", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(line_refused),
    .fields = line_refused_fields, .field_count = sizeof line_refused_fields / sizeof line_refused_fields[0]};

static const ev_entry *const line_entries[] = {&line_opened_entry, &line_in_entry,    &line_out_entry,
                                               &line_closed_entry, &line_taken_entry, &line_refused_entry};

const ev_catalog line_library = {
    .name = "line",
    .scope = EV_SCOPE_LIBRARY,
    .entries = line_entries,
    .entry_count = sizeof line_entries / sizeof line_entries[0],
};
