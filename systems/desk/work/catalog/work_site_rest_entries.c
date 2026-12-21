#include "systems/desk/work/catalog/work_catalog.h"

_Static_assert(sizeof(work_site_rest_set) == WORK_SITE_REST_SET_BYTES, "site_rest_set is 24 bytes");
_Static_assert(offsetof(work_site_rest_set, other_rest_s) == 4, "site_rest_set.other_rest_s at 4");
_Static_assert(offsetof(work_site_rest_set, run_gap_s) == 8, "site_rest_set.run_gap_s at 8");
_Static_assert(offsetof(work_site_rest_set, reserved) == 12, "site_rest_set.reserved at 12");
_Static_assert(sizeof(work_site_hours_set) == WORK_SITE_HOURS_SET_BYTES, "site_hours_set is 16 bytes");
_Static_assert(offsetof(work_site_hours_set, end_min_utc) == 2, "site_hours_set.end_min_utc at 2");
_Static_assert(offsetof(work_site_hours_set, enabled) == 4, "site_hours_set.enabled at 4");
_Static_assert(offsetof(work_site_hours_set, reserved) == 5, "site_hours_set.reserved at 5");
_Static_assert(sizeof(work_site_cleared) == WORK_SITE_CLEARED_BYTES, "site_cleared is 48 bytes");
_Static_assert(offsetof(work_site_cleared, cleared_time_us) == 32, "site_cleared.cleared_time_us at 32");
_Static_assert(offsetof(work_site_cleared, person_id) == 40, "site_cleared.person_id at 40");
_Static_assert(offsetof(work_site_cleared, stop_reason) == 44, "site_cleared.stop_reason at 44");
_Static_assert(offsetof(work_site_cleared, reserved) == 45, "site_cleared.reserved at 45");
_Static_assert(sizeof(work_site_clear_refused) == WORK_SITE_CLEAR_REFUSED_BYTES, "site_clear_refused is 48 bytes");
_Static_assert(offsetof(work_site_clear_refused, person_id) == 32, "site_clear_refused.person_id at 32");
_Static_assert(offsetof(work_site_clear_refused, reason) == 36, "site_clear_refused.reason at 36");
_Static_assert(offsetof(work_site_clear_refused, stop_reason) == 37, "site_clear_refused.stop_reason at 37");
_Static_assert(offsetof(work_site_clear_refused, reserved) == 38, "site_clear_refused.reserved at 38");
_Static_assert(sizeof(work_person_needed) == WORK_PERSON_NEEDED_BYTES, "person_needed is 48 bytes");
_Static_assert(offsetof(work_person_needed, rest_until_us) == 32, "person_needed.rest_until_us at 32");
_Static_assert(offsetof(work_person_needed, run_id) == 40, "person_needed.run_id at 40");
_Static_assert(offsetof(work_person_needed, stop_reason) == 44, "person_needed.stop_reason at 44");
_Static_assert(offsetof(work_person_needed, reserved) == 45, "person_needed.reserved at 45");
_Static_assert(sizeof(work_site_start_refused) == WORK_SITE_START_REFUSED_BYTES, "site_start_refused is 56 bytes");
_Static_assert(offsetof(work_site_start_refused, until_us) == 32, "site_start_refused.until_us at 32");
_Static_assert(offsetof(work_site_start_refused, run_id) == 40, "site_start_refused.run_id at 40");
_Static_assert(offsetof(work_site_start_refused, reason) == 44, "site_start_refused.reason at 44");
_Static_assert(offsetof(work_site_start_refused, stop_reason) == 45, "site_start_refused.stop_reason at 45");
_Static_assert(offsetof(work_site_start_refused, reserved) == 46, "site_start_refused.reserved at 46");
_Static_assert(sizeof(work_site_enabled_set) == WORK_SITE_ENABLED_SET_BYTES, "site_enabled_set is 48 bytes");
_Static_assert(offsetof(work_site_enabled_set, changed_time_us) == 32, "site_enabled_set.changed_time_us at 32");
_Static_assert(offsetof(work_site_enabled_set, person_id) == 40, "site_enabled_set.person_id at 40");
_Static_assert(offsetof(work_site_enabled_set, enabled) == 44, "site_enabled_set.enabled at 44");
_Static_assert(offsetof(work_site_enabled_set, reserved) == 45, "site_enabled_set.reserved at 45");
_Static_assert(sizeof(work_site_rested) == WORK_SITE_RESTED_BYTES, "site_rested is 56 bytes");
_Static_assert(offsetof(work_site_rested, rest_until_us) == 32, "site_rested.rest_until_us at 32");
_Static_assert(offsetof(work_site_rested, requested_time_us) == 40, "site_rested.requested_time_us at 40");
_Static_assert(offsetof(work_site_rested, person_id) == 48, "site_rested.person_id at 48");
_Static_assert(offsetof(work_site_rested, reserved) == 52, "site_rested.reserved at 52");

static const ev_field work_site_rest_set_fields[] = {
    {.name = "warning_rest_s", .scalar = EV_U32, .offset = offsetof(work_site_rest_set, warning_rest_s),
     .count = 1, .bounded = true, .low = WORK_WARN_REST_MIN_S, .high = WORK_WARN_REST_MAX_S},
    {.name = "other_rest_s", .scalar = EV_U32, .offset = offsetof(work_site_rest_set, other_rest_s),
     .count = 1, .bounded = true, .low = 0, .high = WORK_OTHER_REST_MAX_S},
    {.name = "run_gap_s", .scalar = EV_U32, .offset = offsetof(work_site_rest_set, run_gap_s),
     .count = 1, .bounded = true, .low = 0, .high = WORK_RUN_GAP_MAX_S},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_site_rest_set, reserved), .count = 12},
};

static const ev_field work_site_hours_set_fields[] = {
    {.name = "start_min_utc", .scalar = EV_U16, .offset = offsetof(work_site_hours_set, start_min_utc),
     .count = 1, .bounded = true, .low = 0, .high = WORK_UTC_MIN_MAX},
    {.name = "end_min_utc", .scalar = EV_U16, .offset = offsetof(work_site_hours_set, end_min_utc),
     .count = 1, .bounded = true, .low = 0, .high = WORK_UTC_MIN_MAX},
    {.name = "enabled", .scalar = EV_U8, .offset = offsetof(work_site_hours_set, enabled), .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_site_hours_set, reserved), .count = 11},
};

static const ev_field work_site_cleared_fields[] = {
    {.name = "site_key", .scalar = EV_U8, .offset = offsetof(work_site_cleared, site_key), .count = WORK_HASH_BYTES},
    {.name = "cleared_time_us", .scalar = EV_I64, .offset = offsetof(work_site_cleared, cleared_time_us), .count = 1},
    {.name = "person_id", .scalar = EV_U32, .offset = offsetof(work_site_cleared, person_id), .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "stop_reason", .scalar = EV_U8, .offset = offsetof(work_site_cleared, stop_reason),
     .count = 1, .bounded = true, .low = WORK_STOP_NONE, .high = WORK_STOP_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_site_cleared, reserved), .count = 3},
};

static const ev_field work_site_clear_refused_fields[] = {
    {.name = "site_key", .scalar = EV_U8, .offset = offsetof(work_site_clear_refused, site_key), .count = WORK_HASH_BYTES},
    {.name = "person_id", .scalar = EV_U32, .offset = offsetof(work_site_clear_refused, person_id), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(work_site_clear_refused, reason),
     .count = 1, .bounded = true, .low = WORK_CLEAR_REFUSE_UNKNOWN_SITE, .high = WORK_CLEAR_REFUSE_MAX},
    {.name = "stop_reason", .scalar = EV_U8, .offset = offsetof(work_site_clear_refused, stop_reason),
     .count = 1, .bounded = true, .low = WORK_STOP_NONE, .high = WORK_STOP_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_site_clear_refused, reserved), .count = 10},
};

static const ev_field work_person_needed_fields[] = {
    {.name = "site_key", .scalar = EV_U8, .offset = offsetof(work_person_needed, site_key), .count = WORK_HASH_BYTES},
    {.name = "rest_until_us", .scalar = EV_I64, .offset = offsetof(work_person_needed, rest_until_us), .count = 1},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_person_needed, run_id), .count = 1},
    {.name = "stop_reason", .scalar = EV_U8, .offset = offsetof(work_person_needed, stop_reason),
     .count = 1, .bounded = true, .low = WORK_STOP_NONE, .high = WORK_STOP_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_person_needed, reserved), .count = 3},
};

static const ev_field work_site_start_refused_fields[] = {
    {.name = "site_key", .scalar = EV_U8, .offset = offsetof(work_site_start_refused, site_key), .count = WORK_HASH_BYTES},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(work_site_start_refused, until_us), .count = 1},
    {.name = "run_id", .scalar = EV_U32, .offset = offsetof(work_site_start_refused, run_id), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(work_site_start_refused, reason),
     .count = 1, .bounded = true, .low = WORK_START_WAITS_PERSON, .high = WORK_START_REFUSE_MAX},
    {.name = "stop_reason", .scalar = EV_U8, .offset = offsetof(work_site_start_refused, stop_reason),
     .count = 1, .bounded = true, .low = WORK_STOP_NONE, .high = WORK_STOP_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_site_start_refused, reserved), .count = 10},
};

static const ev_field work_site_enabled_set_fields[] = {
    {.name = "site_key", .scalar = EV_U8, .offset = offsetof(work_site_enabled_set, site_key), .count = WORK_HASH_BYTES},
    {.name = "changed_time_us", .scalar = EV_I64, .offset = offsetof(work_site_enabled_set, changed_time_us), .count = 1},
    {.name = "person_id", .scalar = EV_U32, .offset = offsetof(work_site_enabled_set, person_id),
     .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "enabled", .scalar = EV_U8, .offset = offsetof(work_site_enabled_set, enabled),
     .count = 1, .bounded = true, .low = 0, .high = 1},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_site_enabled_set, reserved), .count = 3},
};

static const ev_field work_site_rested_fields[] = {
    {.name = "site_key", .scalar = EV_U8, .offset = offsetof(work_site_rested, site_key), .count = WORK_HASH_BYTES},
    {.name = "rest_until_us", .scalar = EV_I64, .offset = offsetof(work_site_rested, rest_until_us), .count = 1},
    {.name = "requested_time_us", .scalar = EV_I64, .offset = offsetof(work_site_rested, requested_time_us), .count = 1},
    {.name = "person_id", .scalar = EV_U32, .offset = offsetof(work_site_rested, person_id),
     .count = 1, .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED, .offset = offsetof(work_site_rested, reserved), .count = 4},
};

const ev_entry work_site_rest_set_entry = { .name = "work.site_rest_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_site_rest_set), .fields = work_site_rest_set_fields,
    .field_count = sizeof work_site_rest_set_fields / sizeof work_site_rest_set_fields[0]};

const ev_entry work_site_hours_set_entry = { .name = "work.site_hours_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_site_hours_set), .fields = work_site_hours_set_fields,
    .field_count = sizeof work_site_hours_set_fields / sizeof work_site_hours_set_fields[0]};

const ev_entry work_site_cleared_entry = { .name = "work.site_cleared", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_site_cleared), .fields = work_site_cleared_fields,
    .field_count = sizeof work_site_cleared_fields / sizeof work_site_cleared_fields[0]};

const ev_entry work_site_clear_refused_entry = { .name = "work.site_clear_refused", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_site_clear_refused), .fields = work_site_clear_refused_fields,
    .field_count = sizeof work_site_clear_refused_fields / sizeof work_site_clear_refused_fields[0]};

const ev_entry work_person_needed_entry = { .name = "work.person_needed", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_person_needed), .fields = work_person_needed_fields,
    .field_count = sizeof work_person_needed_fields / sizeof work_person_needed_fields[0]};

const ev_entry work_site_start_refused_entry = { .name = "work.site_start_refused", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_site_start_refused), .fields = work_site_start_refused_fields,
    .field_count = sizeof work_site_start_refused_fields / sizeof work_site_start_refused_fields[0]};

const ev_entry work_site_enabled_set_entry = { .name = "work.site_enabled_set", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_site_enabled_set), .fields = work_site_enabled_set_fields,
    .field_count = sizeof work_site_enabled_set_fields / sizeof work_site_enabled_set_fields[0]};

const ev_entry work_site_rested_entry = { .name = "work.site_rested", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(work_site_rested), .fields = work_site_rested_fields,
    .field_count = sizeof work_site_rested_fields / sizeof work_site_rested_fields[0]};
