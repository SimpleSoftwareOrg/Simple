#include "systems/posting/editorial/catalog/editorial_catalog.h"

static const ev_field editorial_switch_agreed_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(editorial_switch_agreed, conn), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(editorial_switch_agreed, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "count", .scalar = EV_U32, .offset = offsetof(editorial_switch_agreed, count), .count = 1},
    {.name = "code", .scalar = EV_U8, .offset = offsetof(editorial_switch_agreed, code), .count = EDITORIAL_SWITCH_CODE_BYTES},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_switch_agreed, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(editorial_switch_agreed, reserved), .count = 7},
};

const ev_entry editorial_switch_agreed_entry = {
    .name = "editorial.switch_agreed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_switch_agreed),
    .fields = editorial_switch_agreed_fields,
    .field_count = sizeof editorial_switch_agreed_fields / sizeof editorial_switch_agreed_fields[0]};
