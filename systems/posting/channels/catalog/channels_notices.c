#include "systems/posting/channels/catalog/channels_catalog.h"

static const ev_field channels_notice_ended_fields[] = {
    {.name = "new_chat_id", .scalar = EV_I64, .offset = offsetof(channels_notice_ended, new_chat_id), .count = 1},
    {.name = "number", .scalar = EV_U32, .offset = offsetof(channels_notice_ended, number), .count = 1},
    {.name = "http_status", .scalar = EV_U16, .offset = offsetof(channels_notice_ended, http_status), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_HTTP_STATUS_MAX},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(channels_notice_ended, result), .count = 1,
     .bounded = true, .low = CHANNELS_NOTICE_ARRIVED, .high = CHANNELS_NOTICE_UNSURE},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(channels_notice_ended, why), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_NOTICE_WHY_MAX},
    {.name = "stopped", .scalar = EV_U8, .offset = offsetof(channels_notice_ended, stopped), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(channels_notice_ended, reserved),
     .count = 7},
};

const ev_entry channels_notice_ended_entry = {
    .name = "channels.notice_ended", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_notice_ended),
    .fields = channels_notice_ended_fields,
    .field_count = sizeof channels_notice_ended_fields / sizeof channels_notice_ended_fields[0]};
