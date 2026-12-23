#include "systems/posting/editorial/catalog/editorial_catalog.h"

static const ev_field editorial_notices_set_fields[] = {
    {.name = "chat_id", .scalar = EV_I64, .offset = offsetof(editorial_notices_set, chat_id), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(editorial_notices_set, person), .count = 1},
    {.name = "daily_min", .scalar = EV_U16, .offset = offsetof(editorial_notices_set, daily_min), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_NOTICES_DAY_MINUTES - 1},
    {.name = "quiet_from_min", .scalar = EV_U16, .offset = offsetof(editorial_notices_set, quiet_from_min), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_NOTICES_DAY_MINUTES - 1},
    {.name = "quiet_to_min", .scalar = EV_U16, .offset = offsetof(editorial_notices_set, quiet_to_min), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_NOTICES_DAY_MINUTES - 1},
    {.name = "enabled", .scalar = EV_U8, .offset = offsetof(editorial_notices_set, enabled), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(editorial_notices_set, reserved),
     .count = 5},
};

static const ev_field editorial_notice_wanted_fields[] = {
    {.name = "number", .scalar = EV_U32, .offset = offsetof(editorial_notice_wanted, number), .count = 1},
    {.name = "local_day", .scalar = EV_I32, .offset = offsetof(editorial_notice_wanted, local_day), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_RULE_DAY_MAX},
    {.name = "alerts", .scalar = EV_U16, .offset = offsetof(editorial_notice_wanted, alerts), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_NOTICES_ROWS_MAX},
    {.name = "text_bytes", .scalar = EV_U16, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_notice_wanted, text_bytes), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_NOTICE_TEXT_MAX},
    {.name = "is_daily", .scalar = EV_U8, .offset = offsetof(editorial_notice_wanted, is_daily), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "is_first", .scalar = EV_U8, .offset = offsetof(editorial_notice_wanted, is_first), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(editorial_notice_wanted, reserved),
     .count = 2},
};

static const ev_field editorial_notices_told_fields[] = {
    {.name = "number", .scalar = EV_U32, .offset = offsetof(editorial_notices_told, number), .count = 1},
    {.name = "count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(editorial_notices_told, count),
     .count = 1, .bounded = true, .low = 0, .high = EDITORIAL_NOTICES_ROWS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(editorial_notices_told, reserved),
     .count = 2},
};

static const ev_field editorial_notices_row_fields[] = {
    {.name = "subject", .scalar = EV_U8, .offset = offsetof(editorial_notices_row, subject), .count = EDITORIAL_ID_BYTES},
    {.name = "opened_us", .scalar = EV_I64, .offset = offsetof(editorial_notices_row, opened_us), .count = 1},
    {.name = "told_us", .scalar = EV_I64, .offset = offsetof(editorial_notices_row, told_us), .count = 1},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(editorial_notices_row, kind), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(editorial_notices_row, reason), .count = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(editorial_notices_row, reserved),
     .count = 6},
};

const ev_entry editorial_notices_set_entry = {
    .name = "editorial.notices_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_notices_set),
    .fields = editorial_notices_set_fields,
    .field_count = sizeof editorial_notices_set_fields / sizeof editorial_notices_set_fields[0]};

const ev_entry editorial_notice_wanted_entry = {
    .name = "editorial.notice_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_notice_wanted),
    .fields = editorial_notice_wanted_fields,
    .field_count = sizeof editorial_notice_wanted_fields / sizeof editorial_notice_wanted_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_NOTICE_TEXT_MAX};

const ev_entry editorial_notices_told_entry = {
    .name = "editorial.notices_told", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_notices_told),
    .fields = editorial_notices_told_fields,
    .field_count = sizeof editorial_notices_told_fields / sizeof editorial_notices_told_fields[0],
    .tail = EV_TAIL_RECORDS, .tail_max_bytes = EDITORIAL_NOTICES_TOLD_TAIL_MAX,
    .tail_record_bytes = sizeof(editorial_notices_row), .tail_fields = editorial_notices_row_fields,
    .tail_field_count = sizeof editorial_notices_row_fields / sizeof editorial_notices_row_fields[0]};
