#include "systems/posting/editorial/catalog/editorial_catalog.h"

static const ev_field editorial_pub_follow_op_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_follow_op, pub_id), .count = EDITORIAL_ID_BYTES},
    {.name = "old_pub_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_follow_op, old_pub_id), .count = EDITORIAL_ID_BYTES},
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_follow_op, post_id), .count = EDITORIAL_ID_BYTES},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_pub_follow_op, revision), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "operation", .scalar = EV_U8, .offset = offsetof(editorial_pub_follow_op, operation), .count = 1, .bounded = true, .low = 2, .high = 3},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_pub_follow_op, channel), .count = 1, .bounded = true, .low = 1,
    .high = EDITORIAL_CHANNELS_MAX},
    {.name = "remote_id_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(editorial_pub_follow_op, remote_id_bytes), .count = 1,
    .bounded = true, .low = 0, .high = EDITORIAL_PUB_FOLLOW_REMOTE_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(editorial_pub_follow_op, reserved), .count = 8},
};
static const ev_field editorial_pub_follow_alert_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_follow_alert, pub_id), .count = EDITORIAL_ID_BYTES},
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_follow_alert, post_id), .count = EDITORIAL_ID_BYTES},
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_follow_alert, event_id), .count = EDITORIAL_ID_BYTES},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_pub_follow_alert, revision), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_pub_follow_alert, channel), .count = 1, .bounded = true, .low = 1,
    .high = EDITORIAL_CHANNELS_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(editorial_pub_follow_alert, reason), .count = 1, .bounded = true, .low = 1,
    .high = EDITORIAL_FOLLOW_ALERT_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(editorial_pub_follow_alert, reserved), .count = 2},
};
static const ev_field editorial_pub_follow_closed_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_follow_closed, pub_id), .count = EDITORIAL_ID_BYTES},
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_follow_closed, post_id), .count = EDITORIAL_ID_BYTES},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_pub_follow_closed, channel), .count = 1, .bounded = true, .low = 1,
    .high = EDITORIAL_CHANNELS_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(editorial_pub_follow_closed, reason), .count = 1, .bounded = true, .low = 1,
    .high = EDITORIAL_FOLLOW_CLOSED_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(editorial_pub_follow_closed, reserved), .count = 6},
};
const ev_entry editorial_pub_follow_op_entry = {
    .name = "editorial.pub_follow_op", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(editorial_pub_follow_op),
    .fields = editorial_pub_follow_op_fields, .field_count = sizeof editorial_pub_follow_op_fields / sizeof editorial_pub_follow_op_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_PUB_FOLLOW_REMOTE_MAX};
const ev_entry editorial_pub_follow_alert_entry = {
    .name = "editorial.pub_follow_alert", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(editorial_pub_follow_alert),
    .fields = editorial_pub_follow_alert_fields, .field_count = sizeof editorial_pub_follow_alert_fields / sizeof editorial_pub_follow_alert_fields[0]};
const ev_entry editorial_pub_follow_closed_entry = {
    .name = "editorial.pub_follow_closed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(editorial_pub_follow_closed),
    .fields = editorial_pub_follow_closed_fields, .field_count = sizeof editorial_pub_follow_closed_fields / sizeof editorial_pub_follow_closed_fields[0]};
