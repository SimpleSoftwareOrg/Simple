#include "lib/mod/page/catalog/page_catalog.h"

static const ev_field page_asked_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(page_asked, starts), .count = 1},
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(page_asked, conn), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "email_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(page_asked, email_bytes), .count = 1,
     .bounded = true, .low = 1, .high = PAGE_EMAIL_MAX},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(page_asked, text_bytes), .count = 1,
     .bounded = true, .low = PAGE_ASKED_TEXT_MIN, .high = PAGE_ASKED_TEXT_MAX},
    {.name = "route", .scalar = EV_U8, .offset = offsetof(page_asked, route), .count = 1,
     .bounded = true, .low = PAGE_ROUTE_ACTION, .high = PAGE_ROUTE_ACTION},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(page_asked, reserved), .count = PAGE_ASKED_RESERVED},
};

static const ev_field page_answered_fields[] = {
    {.name = "starts", .scalar = EV_U64, .offset = offsetof(page_answered, starts), .count = 1},
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(page_answered, conn), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "number", .scalar = EV_U32, .offset = offsetof(page_answered, number), .count = 1},
    {.name = "status", .scalar = EV_U16, .offset = offsetof(page_answered, status), .count = 1,
     .bounded = true, .low = PAGE_STATUS_LOW, .high = PAGE_STATUS_HIGH},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(page_answered, text_bytes), .count = 1,
     .bounded = true, .low = 0, .high = PAGE_ANSWERED_TEXT_MAX},
};

const ev_entry page_asked_entry = {
    .name = "page.asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(page_asked),
    .fields = page_asked_fields, .field_count = sizeof page_asked_fields / sizeof page_asked_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PAGE_EMAIL_MAX + PAGE_ASKED_TEXT_MAX};

const ev_entry page_answered_entry = {
    .name = "page.answered", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(page_answered),
    .fields = page_answered_fields, .field_count = sizeof page_answered_fields / sizeof page_answered_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = PAGE_ANSWERED_TEXT_MAX};

static const ev_entry *const page_entries[] = {
    &page_asked_entry,
    &page_answered_entry,
};

const ev_catalog page_library = {
    .name = "page",
    .scope = EV_SCOPE_LIBRARY,
    .entries = page_entries,
    .entry_count = sizeof page_entries / sizeof page_entries[0],
};
