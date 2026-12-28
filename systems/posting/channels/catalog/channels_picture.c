#include "systems/posting/channels/catalog/channels_catalog.h"

static const ev_field channels_picture_wanted_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(channels_picture_wanted, pub_id), .count = CHANNELS_ID_BYTES},
    {.name = "since_utc", .scalar = EV_I64, .offset = offsetof(channels_picture_wanted, since_utc), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_picture_wanted, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(channels_picture_wanted, reserved),
     .count = 7},
};

static const ev_field channels_picture_said_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(channels_picture_said, pub_id), .count = CHANNELS_ID_BYTES},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_picture_said, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "said", .scalar = EV_U8, .offset = offsetof(channels_picture_said, said), .count = 1,
     .bounded = true, .low = CHANNELS_PICTURE_SAME, .high = CHANNELS_PICTURE_SILENT},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(channels_picture_said, reserved),
     .count = 6},
};

const ev_entry channels_picture_wanted_entry = {
    .name = "channels.picture_wanted", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_picture_wanted),
    .fields = channels_picture_wanted_fields,
    .field_count = sizeof channels_picture_wanted_fields / sizeof channels_picture_wanted_fields[0]};

const ev_entry channels_picture_said_entry = {
    .name = "channels.picture_said", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_picture_said),
    .fields = channels_picture_said_fields,
    .field_count = sizeof channels_picture_said_fields / sizeof channels_picture_said_fields[0]};
