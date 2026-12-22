#include "systems/posting/channels/catalog/channels_catalog.h"

static const ev_field channels_quota_read_fields[] = {
    {.name = "used", .scalar = EV_U32, .offset = offsetof(channels_quota_read, used), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "total", .scalar = EV_U32, .offset = offsetof(channels_quota_read, total), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "read_utc", .scalar = EV_I64, .offset = offsetof(channels_quota_read, read_utc), .count = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_quota_read, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_quota_read, reserved), .count = 7},
};

const ev_entry channels_quota_read_entry = {
    .name = "channels.quota_read", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_quota_read),
    .fields = channels_quota_read_fields,
    .field_count = sizeof channels_quota_read_fields / sizeof channels_quota_read_fields[0]};

static const ev_field channels_quota_failed_fields[] = {
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(channels_quota_failed, channel), .count = 1,
     .bounded = true, .low = 1, .high = CHANNELS_CHANNELS_MAX},
    {.name = "result", .scalar = EV_U8, .offset = offsetof(channels_quota_failed, result), .count = 1,
     .bounded = true, .low = CHANNELS_RESULT_RETRY, .high = CHANNELS_RESULT_UNKNOWN},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_quota_failed, reserved), .count = 2},
    {.name = "wait_s", .scalar = EV_U32, .offset = offsetof(channels_quota_failed, wait_s), .count = 1,
     .bounded = true, .low = 0, .high = CHANNELS_WAIT_MAX_S},
    {.name = "outcall_outcome", .scalar = EV_U8,
     .offset = offsetof(channels_quota_failed, outcall_outcome), .count = 1,
     .bounded = true, .low = 0, .high = OUTCALL_OUTCOME_MAX},
    {.name = "reserved_tail", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(channels_quota_failed, reserved_tail), .count = 7},
};

const ev_entry channels_quota_failed_entry = {
    .name = "channels.quota_failed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(channels_quota_failed),
    .fields = channels_quota_failed_fields,
    .field_count = sizeof channels_quota_failed_fields / sizeof channels_quota_failed_fields[0]};
