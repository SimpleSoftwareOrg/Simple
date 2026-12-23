#include "systems/posting/editorial/catalog/editorial_catalog.h"

static const ev_field editorial_rule_zone_set_fields[] = {
    {.name = "std_offset_s", .scalar = EV_I32, .offset = offsetof(editorial_rule_zone_set, std_offset_s),
     .count = 1, .bounded = true, .low = -EDITORIAL_RULE_OFFSET_LIMIT_S, .high = EDITORIAL_RULE_OFFSET_LIMIT_S},
    {.name = "dst_offset_s", .scalar = EV_I32, .offset = offsetof(editorial_rule_zone_set, dst_offset_s),
     .count = 1, .bounded = true, .low = -EDITORIAL_RULE_OFFSET_LIMIT_S, .high = EDITORIAL_RULE_OFFSET_LIMIT_S},
    {.name = "dst_start_month", .scalar = EV_U8, .offset = offsetof(editorial_rule_zone_set, dst_start_month),
     .count = 1, .bounded = true, .low = 0, .high = EDITORIAL_RULE_MONTH_MAX},
    {.name = "dst_start_hour_utc", .scalar = EV_U8,
     .offset = offsetof(editorial_rule_zone_set, dst_start_hour_utc), .count = 1, .bounded = true, .low = 0,
     .high = EDITORIAL_RULE_HOUR_MAX},
    {.name = "dst_end_month", .scalar = EV_U8, .offset = offsetof(editorial_rule_zone_set, dst_end_month),
     .count = 1, .bounded = true, .low = 0, .high = EDITORIAL_RULE_MONTH_MAX},
    {.name = "dst_end_hour_utc", .scalar = EV_U8, .offset = offsetof(editorial_rule_zone_set, dst_end_hour_utc),
     .count = 1, .bounded = true, .low = 0, .high = EDITORIAL_RULE_HOUR_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_rule_zone_set, reserved), .count = 4},
};

static const ev_field editorial_rule_cadence_set_fields[] = {
    {.name = "lead_s", .scalar = EV_U32, .offset = offsetof(editorial_rule_cadence_set, lead_s), .count = 1},
    {.name = "min_gap_s", .scalar = EV_U32, .offset = offsetof(editorial_rule_cadence_set, min_gap_s), .count = 1},
    {.name = "max_per_day", .scalar = EV_U16, .offset = offsetof(editorial_rule_cadence_set, max_per_day),
     .count = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_rule_cadence_set, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "pref_hour", .scalar = EV_U8, .offset = offsetof(editorial_rule_cadence_set, pref_hour), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_RULE_HOUR_MAX},
    {.name = "pref_minute", .scalar = EV_U8, .offset = offsetof(editorial_rule_cadence_set, pref_minute), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_RULE_MINUTE_MAX},
    {.name = "quiet_weekdays", .scalar = EV_U8, .offset = offsetof(editorial_rule_cadence_set, quiet_weekdays),
     .count = 1, .bounded = true, .low = 0, .high = EDITORIAL_RULE_WEEKDAYS_MASK},
    {.name = "forbid_prices", .scalar = EV_U8, .offset = offsetof(editorial_rule_cadence_set, forbid_prices),
     .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "order_rank", .scalar = EV_U8, .offset = offsetof(editorial_rule_cadence_set, order_rank), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_CHANNELS_MAX},
};

static const ev_field editorial_rule_quiet_date_fields[] = {
    {.name = "local_day", .scalar = EV_I32, .offset = offsetof(editorial_rule_quiet_date, local_day), .count = 1,
     .bounded = true, .low = 0, .high = EDITORIAL_RULE_DAY_MAX},
};

static const ev_field editorial_rule_term_fields[] = {
    {.name = "term_bytes", .scalar = EV_U8, .role = EV_TAIL_PART,
     .offset = offsetof(editorial_rule_term, term_bytes), .count = 1, .bounded = true, .low = 1,
     .high = EDITORIAL_RULE_TERM_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_rule_term, reserved), .count = 7},
};

static const ev_field editorial_rule_slot_set_fields[] = {
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(editorial_rule_slot_set, event_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "due_utc", .scalar = EV_I64, .offset = offsetof(editorial_rule_slot_set, due_utc), .count = 1},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_rule_slot_set, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_rule_slot_set, reserved), .count = 7},
};

static const ev_field editorial_rule_slot_removed_fields[] = {
    {.name = "event_id", .scalar = EV_U8, .offset = offsetof(editorial_rule_slot_removed, event_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_rule_slot_removed, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_rule_slot_removed, reserved), .count = 7},
};

static const ev_field editorial_post_missed_fields[] = {
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_post_missed, post_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "due_utc", .scalar = EV_I64, .offset = offsetof(editorial_post_missed, due_utc), .count = 1},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_post_missed, revision), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_post_missed, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_post_missed, reserved), .count = 3},
};

static const ev_field editorial_missed_limit_set_fields[] = {
    {.name = "limit_s", .scalar = EV_U32, .offset = offsetof(editorial_missed_limit_set, limit_s), .count = 1,
     .bounded = true, .low = EDITORIAL_MISSED_LIMIT_MIN_S, .high = EDITORIAL_MISSED_LIMIT_MAX_S},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_missed_limit_set, reserved), .count = 4},
};

const ev_entry editorial_rule_zone_set_entry = {
    .name = "editorial.rule_zone_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(editorial_rule_zone_set),
    .fields = editorial_rule_zone_set_fields,
    .field_count = sizeof editorial_rule_zone_set_fields / sizeof editorial_rule_zone_set_fields[0]};

const ev_entry editorial_rule_cadence_set_entry = {
    .name = "editorial.rule_cadence_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(editorial_rule_cadence_set),
    .fields = editorial_rule_cadence_set_fields,
    .field_count = sizeof editorial_rule_cadence_set_fields / sizeof editorial_rule_cadence_set_fields[0]};

const ev_entry editorial_rule_quiet_date_set_entry = {
    .name = "editorial.rule_quiet_date_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(editorial_rule_quiet_date),
    .fields = editorial_rule_quiet_date_fields,
    .field_count = sizeof editorial_rule_quiet_date_fields / sizeof editorial_rule_quiet_date_fields[0]};

const ev_entry editorial_rule_quiet_date_removed_entry = {
    .name = "editorial.rule_quiet_date_removed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_rule_quiet_date),
    .fields = editorial_rule_quiet_date_fields,
    .field_count = sizeof editorial_rule_quiet_date_fields / sizeof editorial_rule_quiet_date_fields[0]};

const ev_entry editorial_rule_term_added_entry = {
    .name = "editorial.rule_term_added", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_rule_term),
    .fields = editorial_rule_term_fields, .field_count = sizeof editorial_rule_term_fields / sizeof editorial_rule_term_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_RULE_TERM_MAX};

const ev_entry editorial_rule_term_removed_entry = {
    .name = "editorial.rule_term_removed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_rule_term),
    .fields = editorial_rule_term_fields, .field_count = sizeof editorial_rule_term_fields / sizeof editorial_rule_term_fields[0],
    .tail = EV_TAIL_TEXT, .tail_max_bytes = EDITORIAL_RULE_TERM_MAX};

const ev_entry editorial_rule_slot_set_entry = {
    .name = "editorial.rule_slot_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_rule_slot_set),
    .fields = editorial_rule_slot_set_fields,
    .field_count = sizeof editorial_rule_slot_set_fields / sizeof editorial_rule_slot_set_fields[0]};

const ev_entry editorial_rule_slot_removed_entry = {
    .name = "editorial.rule_slot_removed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_rule_slot_removed),
    .fields = editorial_rule_slot_removed_fields,
    .field_count = sizeof editorial_rule_slot_removed_fields / sizeof editorial_rule_slot_removed_fields[0]};

const ev_entry editorial_post_missed_entry = {
    .name = "editorial.post_missed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_post_missed),
    .fields = editorial_post_missed_fields,
    .field_count = sizeof editorial_post_missed_fields / sizeof editorial_post_missed_fields[0]};

const ev_entry editorial_missed_limit_set_entry = {
    .name = "editorial.missed_limit_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_missed_limit_set),
    .fields = editorial_missed_limit_set_fields,
    .field_count = sizeof editorial_missed_limit_set_fields / sizeof editorial_missed_limit_set_fields[0]};

static const ev_field editorial_planning_window_set_fields[] = {
    {.name = "days_before", .scalar = EV_U16, .offset = offsetof(editorial_planning_window_set, days_before),
     .count = 1, .bounded = true, .low = EDITORIAL_PLANNING_WINDOW_MIN_DAYS,
     .high = EDITORIAL_PLANNING_WINDOW_MAX_DAYS},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_planning_window_set, reserved), .count = 6},
};

static const ev_field editorial_pub_attention_fields[] = {
    {.name = "pub_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_attention, pub_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "post_id", .scalar = EV_U8, .offset = offsetof(editorial_pub_attention, post_id),
     .count = EDITORIAL_ID_BYTES},
    {.name = "revision", .scalar = EV_U32, .offset = offsetof(editorial_pub_attention, revision), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_pub_attention, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(editorial_pub_attention, reason), .count = 1,
     .bounded = true, .low = EDITORIAL_ATTENTION_EVENT_CHANGED, .high = EDITORIAL_ATTENTION_ADDRESS_CHANGED},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_pub_attention, reserved), .count = 2},
};

const ev_entry editorial_planning_window_set_entry = {
    .name = "editorial.planning_window_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_planning_window_set),
    .fields = editorial_planning_window_set_fields,
    .field_count = sizeof editorial_planning_window_set_fields / sizeof editorial_planning_window_set_fields[0]};

const ev_entry editorial_pub_attention_needed_entry = {
    .name = "editorial.pub_attention_needed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_pub_attention),
    .fields = editorial_pub_attention_fields,
    .field_count = sizeof editorial_pub_attention_fields / sizeof editorial_pub_attention_fields[0]};

static const ev_field editorial_rule_week_batch_fields[] = {
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_rule_week_batch, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "enabled", .scalar = EV_U8, .offset = offsetof(editorial_rule_week_batch, enabled), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_rule_week_batch, reserved), .count = 6},
};

static const ev_field editorial_week_batch_released_fields[] = {
    {.name = "week_day", .scalar = EV_I32, .offset = offsetof(editorial_week_batch_released, week_day),
     .count = 1, .bounded = true, .low = 0, .high = EDITORIAL_RULE_DAY_MAX},
    {.name = "total", .scalar = EV_U16, .offset = offsetof(editorial_week_batch_released, total), .count = 1,
     .bounded = true, .low = 1, .high = 2048},
    {.name = "left_out", .scalar = EV_U16, .offset = offsetof(editorial_week_batch_released, left_out),
     .count = 1, .bounded = true, .low = 0, .high = 2048},
    {.name = "channel", .scalar = EV_U8, .offset = offsetof(editorial_week_batch_released, channel), .count = 1,
     .bounded = true, .low = 1, .high = EDITORIAL_CHANNELS_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(editorial_week_batch_released, reserved), .count = 3},
};

const ev_entry editorial_rule_week_batch_set_entry = {
    .name = "editorial.rule_week_batch_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_rule_week_batch),
    .fields = editorial_rule_week_batch_fields,
    .field_count = sizeof editorial_rule_week_batch_fields / sizeof editorial_rule_week_batch_fields[0]};

const ev_entry editorial_week_batch_released_entry = {
    .name = "editorial.week_batch_released", .border = EV_INTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(editorial_week_batch_released),
    .fields = editorial_week_batch_released_fields,
    .field_count = sizeof editorial_week_batch_released_fields / sizeof editorial_week_batch_released_fields[0]};
