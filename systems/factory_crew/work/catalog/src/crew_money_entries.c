#include "systems/factory_crew/work/catalog/crew_money_records.h"

static const ev_field crew_limit_seen_fields[] = {
    {.name = "account", .scalar = EV_U64, .offset = offsetof(crew_limit_seen, account), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "read_us", .scalar = EV_I64, .offset = offsetof(crew_limit_seen, read_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "resets_us", .scalar = EV_I64, .offset = offsetof(crew_limit_seen, resets_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "early_end_us", .scalar = EV_I64, .offset = offsetof(crew_limit_seen, early_end_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "late_end_us", .scalar = EV_I64, .offset = offsetof(crew_limit_seen, late_end_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "used_ppm", .scalar = EV_U32, .offset = offsetof(crew_limit_seen, used_ppm), .count = 1},
    {.name = "pace_ppm_per_hour", .scalar = EV_U32, .offset = offsetof(crew_limit_seen, pace_ppm_per_hour), .count = 1},
    {.name = "window", .scalar = EV_U8, .offset = offsetof(crew_limit_seen, window), .count = 1,
     .bounded = true, .low = 1, .high = CREW_WINDOW_MOST},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(crew_limit_seen, state), .count = 1,
     .bounded = true, .low = CREW_LIMIT_EMPTY, .high = CREW_LIMIT_EMPTIES},
    {.name = "known", .scalar = EV_U8, .offset = offsetof(crew_limit_seen, known), .count = 1,
     .bounded = true, .low = 0, .high = CREW_LIMIT_KNOWN_ALL},
    {.name = "source", .scalar = EV_U8, .offset = offsetof(crew_limit_seen, source), .count = 1,
     .bounded = true, .low = CREW_FROM_USAGE, .high = CREW_FROM_REFUSAL},
    {.name = "limit_group", .scalar = EV_U8, .offset = offsetof(crew_limit_seen, limit_group), .count = 1,
     .bounded = true, .low = CREW_LIMIT_WHOLE_ACCOUNT, .high = CREW_LIMIT_GROUP_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_limit_seen, reserved), .count = 3},
};

static const ev_field crew_pace_changed_fields[] = {
    {.name = "account", .scalar = EV_U64, .offset = offsetof(crew_pace_changed, account), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "owner", .scalar = EV_U64, .offset = offsetof(crew_pace_changed, owner), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "since_us", .scalar = EV_I64, .offset = offsetof(crew_pace_changed, since_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "resets_us", .scalar = EV_I64, .offset = offsetof(crew_pace_changed, resets_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "forecast_ppm", .scalar = EV_U32, .offset = offsetof(crew_pace_changed, forecast_ppm), .count = 1},
    {.name = "goal_ppm", .scalar = EV_U32, .offset = offsetof(crew_pace_changed, goal_ppm), .count = 1},
    {.name = "window", .scalar = EV_U8, .offset = offsetof(crew_pace_changed, window), .count = 1,
     .bounded = true, .low = 1, .high = CREW_WINDOW_MOST},
    {.name = "state", .scalar = EV_U8, .offset = offsetof(crew_pace_changed, state), .count = 1,
     .bounded = true, .low = CREW_PACE_NOT_KNOWN, .high = CREW_PACE_SLOW},
    {.name = "limit_group", .scalar = EV_U8, .offset = offsetof(crew_pace_changed, limit_group), .count = 1,
     .bounded = true, .low = CREW_LIMIT_WHOLE_ACCOUNT, .high = CREW_LIMIT_GROUP_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_pace_changed, reserved), .count = 5},
};

static const ev_field crew_reset_held_fields[] = {
    {.name = "account", .scalar = EV_U64, .offset = offsetof(crew_reset_held, account), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U64, .offset = offsetof(crew_reset_held, person), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "valid_until_us", .scalar = EV_I64, .offset = offsetof(crew_reset_held, valid_until_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "count", .scalar = EV_U8, .offset = offsetof(crew_reset_held, count), .count = 1,
     .bounded = true, .low = 0, .high = CREW_RESETS_MOST},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_reset_held, reserved), .count = 7},
};

static const ev_field crew_purse_set_fields[] = {
    {.name = "purse", .scalar = EV_U64, .offset = offsetof(crew_purse_set, purse), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "above", .scalar = EV_U64, .offset = offsetof(crew_purse_set, above), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U64, .offset = offsetof(crew_purse_set, person), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "login", .scalar = EV_U64, .offset = offsetof(crew_purse_set, login), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "limit", .scalar = EV_U64, .offset = offsetof(crew_purse_set, limit), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "act", .scalar = EV_U64, .offset = offsetof(crew_purse_set, act), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "period", .scalar = EV_U8, .offset = offsetof(crew_purse_set, period), .count = 1,
     .bounded = true, .low = CREW_MONTH, .high = CREW_ONCE},
    {.name = "kind", .scalar = EV_U8, .offset = offsetof(crew_purse_set, kind), .count = 1,
     .bounded = true, .low = CREW_PURSE_KEY, .high = CREW_PURSE_COMMON},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_purse_set, reserved), .count = 6},
};

static const ev_field crew_purse_used_fields[] = {
    {.name = "purse", .scalar = EV_U64, .offset = offsetof(crew_purse_used, purse), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "run", .scalar = EV_U64, .offset = offsetof(crew_purse_used, run), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "answer", .scalar = EV_U64, .offset = offsetof(crew_purse_used, answer), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "amount", .scalar = EV_U64, .offset = offsetof(crew_purse_used, amount), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "basis", .scalar = EV_U8, .offset = offsetof(crew_purse_used, basis), .count = 1,
     .bounded = true, .low = CREW_AMOUNT_COMPUTED, .high = CREW_AMOUNT_BILL},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_purse_used, reserved), .count = 7},
};

static const ev_field crew_purse_shut_fields[] = {
    {.name = "purse", .scalar = EV_U64, .offset = offsetof(crew_purse_shut, purse), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "used", .scalar = EV_U64, .offset = offsetof(crew_purse_shut, used), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "limit", .scalar = EV_U64, .offset = offsetof(crew_purse_shut, limit), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(crew_purse_shut, reason), .count = 1,
     .bounded = true, .low = CREW_SHUT_LIMIT, .high = CREW_SHUT_ABOVE},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(crew_purse_shut, reserved), .count = 7},
};

const ev_entry crew_limit_seen_entry = {
    .name = "work.limit_seen", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_limit_seen),
    .fields = crew_limit_seen_fields, .field_count = sizeof crew_limit_seen_fields / sizeof crew_limit_seen_fields[0]};

const ev_entry crew_pace_changed_entry = {
    .name = "work.pace_changed", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_pace_changed),
    .fields = crew_pace_changed_fields, .field_count = sizeof crew_pace_changed_fields / sizeof crew_pace_changed_fields[0]};

const ev_entry crew_reset_held_entry = {
    .name = "work.reset_held", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_reset_held),
    .fields = crew_reset_held_fields, .field_count = sizeof crew_reset_held_fields / sizeof crew_reset_held_fields[0]};

const ev_entry crew_purse_set_entry = {
    .name = "work.purse_set", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_purse_set),
    .fields = crew_purse_set_fields, .field_count = sizeof crew_purse_set_fields / sizeof crew_purse_set_fields[0]};

const ev_entry crew_purse_used_entry = {
    .name = "work.purse_used", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_purse_used),
    .fields = crew_purse_used_fields, .field_count = sizeof crew_purse_used_fields / sizeof crew_purse_used_fields[0]};

const ev_entry crew_purse_shut_entry = {
    .name = "work.purse_shut", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(crew_purse_shut),
    .fields = crew_purse_shut_fields, .field_count = sizeof crew_purse_shut_fields / sizeof crew_purse_shut_fields[0]};
