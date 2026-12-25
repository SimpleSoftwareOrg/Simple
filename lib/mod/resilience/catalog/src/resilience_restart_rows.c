#include "lib/mod/resilience/catalog/resilience_catalog.h"

static const ev_field resilience_outside_seen_fields[] = {
    {.name = "set", .scalar = EV_CHAR, .offset = offsetof(resilience_outside_seen, set), .count = RESILIENCE_SET_BYTES},
    {.name = "taken_us", .scalar = EV_I64, .offset = offsetof(resilience_outside_seen, taken_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "bytes", .scalar = EV_U64, .offset = offsetof(resilience_outside_seen, bytes), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "oldest_us", .scalar = EV_I64, .offset = offsetof(resilience_outside_seen, oldest_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "restored_us", .scalar = EV_I64, .offset = offsetof(resilience_outside_seen, restored_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "outcome", .scalar = EV_U8, .offset = offsetof(resilience_outside_seen, outcome), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_OUTSIDE_OPEN},
    {.name = "equal", .scalar = EV_U8, .offset = offsetof(resilience_outside_seen, equal), .count = 1,
     .bounded = true, .low = 0, .high = RESILIENCE_RESTORE_DIFFERS},
    {.name = "spare_bytes", .scalar = EV_U8, .offset = offsetof(resilience_outside_seen, spare_bytes), .count = 6,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field resilience_restart_asked_fields[] = {
    {.name = "boot", .scalar = EV_U64, .offset = offsetof(resilience_restart_asked, boot), .count = 1},
    {.name = "latest_us", .scalar = EV_I64, .offset = offsetof(resilience_restart_asked, latest_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "person", .scalar = EV_U32, .offset = offsetof(resilience_restart_asked, person), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "machine", .scalar = EV_U8, .offset = offsetof(resilience_restart_asked, machine), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_MACHINE_MOST},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(resilience_restart_asked, why), .count = 1,
     .bounded = true, .low = 0, .high = RESILIENCE_RESTART_FOR_FAULT},
    {.name = "wish", .scalar = EV_U8, .offset = offsetof(resilience_restart_asked, wish), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_WISH_TAKEN_BACK},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(resilience_restart_asked, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field resilience_machine_busy_fields[] = {
    {.name = "boot", .scalar = EV_U64, .offset = offsetof(resilience_machine_busy, boot), .count = 1},
    {.name = "jobs", .scalar = EV_U32, .offset = offsetof(resilience_machine_busy, jobs), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "machine", .scalar = EV_U8, .offset = offsetof(resilience_machine_busy, machine), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_MACHINE_MOST},
    {.name = "refuses", .scalar = EV_U8, .offset = offsetof(resilience_machine_busy, refuses), .count = 1,
     .bounded = true, .low = 0, .high = 1},
    {.name = "spare_bytes", .scalar = EV_U8, .offset = offsetof(resilience_machine_busy, spare_bytes), .count = 2,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field resilience_hold_restart_fields[] = {
    {.name = "boot", .scalar = EV_U64, .offset = offsetof(resilience_hold_restart, boot), .count = 1},
    {.name = "hold", .scalar = EV_U64, .offset = offsetof(resilience_hold_restart, hold), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "since_us", .scalar = EV_I64, .offset = offsetof(resilience_hold_restart, since_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "machine", .scalar = EV_U8, .offset = offsetof(resilience_hold_restart, machine), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_MACHINE_MOST},
    {.name = "sign", .scalar = EV_U8, .offset = offsetof(resilience_hold_restart, sign), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_ENDS},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(resilience_hold_restart, why), .count = 1,
     .bounded = true, .low = 0, .high = RESILIENCE_HOLD_FOR_RELEASE},
    {.name = "spare_bytes", .scalar = EV_U8, .offset = offsetof(resilience_hold_restart, spare_bytes), .count = 5,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field resilience_empty_machine_fields[] = {
    {.name = "asked", .scalar = EV_U64, .offset = offsetof(resilience_empty_machine, asked), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "boot", .scalar = EV_U64, .offset = offsetof(resilience_empty_machine, boot), .count = 1},
    {.name = "machine", .scalar = EV_U8, .offset = offsetof(resilience_empty_machine, machine), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_MACHINE_MOST},
    {.name = "sign", .scalar = EV_U8, .offset = offsetof(resilience_empty_machine, sign), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(resilience_empty_machine, why), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "spare_bytes", .scalar = EV_U8, .offset = offsetof(resilience_empty_machine, spare_bytes), .count = 5,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field resilience_restart_now_fields[] = {
    {.name = "asked", .scalar = EV_U64, .offset = offsetof(resilience_restart_now, asked), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "boot", .scalar = EV_U64, .offset = offsetof(resilience_restart_now, boot), .count = 1},
    {.name = "jobs", .scalar = EV_U32, .offset = offsetof(resilience_restart_now, jobs), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "machine", .scalar = EV_U8, .offset = offsetof(resilience_restart_now, machine), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_MACHINE_MOST},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(resilience_restart_now, why), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_NOW_LATEST_TIME},
    {.name = "spare_bytes", .scalar = EV_U8, .offset = offsetof(resilience_restart_now, spare_bytes), .count = 2,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field resilience_restart_done_fields[] = {
    {.name = "asked", .scalar = EV_U64, .offset = offsetof(resilience_restart_done, asked), .count = 1,
     .bounded = true, .low = 1, .high = INT64_MAX},
    {.name = "boot_before", .scalar = EV_U64, .offset = offsetof(resilience_restart_done, boot_before), .count = 1},
    {.name = "boot_after", .scalar = EV_U64, .offset = offsetof(resilience_restart_done, boot_after), .count = 1},
    {.name = "machine", .scalar = EV_U8, .offset = offsetof(resilience_restart_done, machine), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_MACHINE_MOST},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(resilience_restart_done, how), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_DONE_BY_ITSELF},
    {.name = "spare_bytes", .scalar = EV_U8, .offset = offsetof(resilience_restart_done, spare_bytes), .count = 6,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field resilience_hand_over_fields[] = {
    {.name = "asked", .scalar = EV_U64, .offset = offsetof(resilience_hand_over, asked), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "list", .scalar = EV_U32, .offset = offsetof(resilience_hand_over, list), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "writer", .scalar = EV_U32, .offset = offsetof(resilience_hand_over, writer), .count = 1,
     .bounded = true, .low = 1, .high = UINT32_MAX},
    {.name = "from", .scalar = EV_U8, .offset = offsetof(resilience_hand_over, from), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_MACHINE_MOST},
    {.name = "into", .scalar = EV_U8, .offset = offsetof(resilience_hand_over, into), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_MACHINE_MOST},
    {.name = "why", .scalar = EV_U8, .offset = offsetof(resilience_hand_over, why), .count = 1,
     .bounded = true, .low = 1, .high = RESILIENCE_HAND_FOR_PERSON},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(resilience_hand_over, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare", .scalar = EV_U32, .offset = offsetof(resilience_hand_over, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field resilience_warned_fields[] = {
    {.name = "set", .scalar = EV_CHAR, .offset = offsetof(resilience_warned, set), .count = RESILIENCE_SET_BYTES},
    {.name = "about", .scalar = EV_U64, .offset = offsetof(resilience_warned, about), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "since_us", .scalar = EV_I64, .offset = offsetof(resilience_warned, since_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "list", .scalar = EV_U32, .offset = offsetof(resilience_warned, list), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "machine", .scalar = EV_U8, .offset = offsetof(resilience_warned, machine), .count = 1,
     .bounded = true, .low = 0, .high = RESILIENCE_MACHINE_MOST},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(resilience_warned, what), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "because", .scalar = EV_U8, .offset = offsetof(resilience_warned, because), .count = 1,
     .bounded = true, .low = 0, .high = UINT8_MAX},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(resilience_warned, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
    {.name = "spare", .scalar = EV_U64, .offset = offsetof(resilience_warned, spare), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

static const ev_field resilience_over_fields[] = {
    {.name = "set", .scalar = EV_CHAR, .offset = offsetof(resilience_over, set), .count = RESILIENCE_SET_BYTES},
    {.name = "about", .scalar = EV_U64, .offset = offsetof(resilience_over, about), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "since_us", .scalar = EV_I64, .offset = offsetof(resilience_over, since_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "until_us", .scalar = EV_I64, .offset = offsetof(resilience_over, until_us), .count = 1,
     .bounded = true, .low = 0, .high = INT64_MAX},
    {.name = "list", .scalar = EV_U32, .offset = offsetof(resilience_over, list), .count = 1,
     .bounded = true, .low = 0, .high = UINT32_MAX},
    {.name = "machine", .scalar = EV_U8, .offset = offsetof(resilience_over, machine), .count = 1,
     .bounded = true, .low = 0, .high = RESILIENCE_MACHINE_MOST},
    {.name = "what", .scalar = EV_U8, .offset = offsetof(resilience_over, what), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "how", .scalar = EV_U8, .offset = offsetof(resilience_over, how), .count = 1,
     .bounded = true, .low = 1, .high = UINT8_MAX},
    {.name = "spare_byte", .scalar = EV_U8, .offset = offsetof(resilience_over, spare_byte), .count = 1,
     .bounded = true, .low = 0, .high = 0},
};

const ev_entry resilience_outside_seen_entry = {
    .name = "resilience.outside_seen", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_outside_seen),
    .fields = resilience_outside_seen_fields,
    .field_count = sizeof resilience_outside_seen_fields / sizeof resilience_outside_seen_fields[0]};

const ev_entry resilience_restart_asked_entry = {
    .name = "resilience.restart_asked", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_restart_asked),
    .fields = resilience_restart_asked_fields,
    .field_count = sizeof resilience_restart_asked_fields / sizeof resilience_restart_asked_fields[0]};

const ev_entry resilience_machine_busy_entry = {
    .name = "resilience.machine_busy", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_machine_busy),
    .fields = resilience_machine_busy_fields,
    .field_count = sizeof resilience_machine_busy_fields / sizeof resilience_machine_busy_fields[0]};

const ev_entry resilience_hold_restart_entry = {
    .name = "resilience.hold_restart", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_hold_restart),
    .fields = resilience_hold_restart_fields,
    .field_count = sizeof resilience_hold_restart_fields / sizeof resilience_hold_restart_fields[0]};

const ev_entry resilience_empty_machine_entry = {
    .name = "resilience.empty_machine", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_empty_machine),
    .fields = resilience_empty_machine_fields,
    .field_count = sizeof resilience_empty_machine_fields / sizeof resilience_empty_machine_fields[0]};

const ev_entry resilience_restart_now_entry = {
    .name = "resilience.restart_now", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_restart_now),
    .fields = resilience_restart_now_fields,
    .field_count = sizeof resilience_restart_now_fields / sizeof resilience_restart_now_fields[0]};

const ev_entry resilience_restart_done_entry = {
    .name = "resilience.restart_done", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_restart_done),
    .fields = resilience_restart_done_fields,
    .field_count = sizeof resilience_restart_done_fields / sizeof resilience_restart_done_fields[0]};

const ev_entry resilience_hand_over_entry = {
    .name = "resilience.hand_over", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_hand_over),
    .fields = resilience_hand_over_fields,
    .field_count = sizeof resilience_hand_over_fields / sizeof resilience_hand_over_fields[0]};

const ev_entry resilience_warned_entry = {
    .name = "resilience.warned", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_warned),
    .fields = resilience_warned_fields,
    .field_count = sizeof resilience_warned_fields / sizeof resilience_warned_fields[0]};

const ev_entry resilience_over_entry = {
    .name = "resilience.over", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(resilience_over),
    .fields = resilience_over_fields,
    .field_count = sizeof resilience_over_fields / sizeof resilience_over_fields[0]};
