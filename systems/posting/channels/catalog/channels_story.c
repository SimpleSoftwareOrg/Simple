#include "systems/posting/channels/catalog/channels_catalog.h"

static const ev_field channels_story_refused_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(channels_story_refused, pub_id),
     .count = CHANNELS_ID_BYTES},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_story_refused, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(channels_story_refused, reason), .count = 1,
     .bounded = true, .low = CHANNELS_STORY_REFUSED_NO_IMAGE, .high = CHANNELS_STORY_REFUSED_MANY_IMAGES},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_story_refused, reserved), .count = 6},
};

const ev_entry channels_story_refused_entry = {
    .name = "channels.story_refused", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_story_refused),
    .fields = channels_story_refused_fields,
    .field_count = sizeof channels_story_refused_fields / sizeof channels_story_refused_fields[0]};
