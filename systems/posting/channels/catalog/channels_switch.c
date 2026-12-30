#include "systems/posting/channels/catalog/channels_catalog.h"

static const ev_field channels_switch_asked_fields[] = {
    {.name = "conn", .scalar = EV_U64, .offset = offsetof(channels_switch_asked, conn), .count = 1},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(channels_switch_asked, person), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "from", .scalar = EV_U32, .offset = offsetof(channels_switch_asked, from), .count = 1},
    {.name = "code", .scalar = EV_U8, .offset = offsetof(channels_switch_asked, code), .count = CHANNELS_SWITCH_CODE_BYTES},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_switch_asked, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "has_code", .scalar = EV_U8, .offset = offsetof(channels_switch_asked, has_code), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(channels_switch_asked, reserved), .count = 6},
};

const ev_entry channels_switch_asked_entry = {
    .name = "channels.switch_asked", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_switch_asked),
    .fields = channels_switch_asked_fields,
    .field_count = sizeof channels_switch_asked_fields / sizeof channels_switch_asked_fields[0]};
