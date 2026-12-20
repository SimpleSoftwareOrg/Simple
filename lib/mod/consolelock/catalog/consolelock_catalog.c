#include "lib/mod/consolelock/catalog/consolelock_catalog.h"

static const ev_field consolelock_probe_fields[] = {
    {.name = "probe_num", .scalar = EV_U64, .offset = offsetof(consolelock_probe, probe_num), .count = 1},
};

static const ev_field consolelock_locked_fields[] = {
    {.name = "probe_num", .scalar = EV_U64, .offset = offsetof(consolelock_locked, probe_num), .count = 1},
    {.name = "reason", .scalar = EV_U8, .offset = offsetof(consolelock_locked, reason), .count = 1,
     .bounded = true, .low = CONSOLELOCK_REASON_HELD, .high = CONSOLELOCK_REASON_IO},
    {.name = "reserved", .scalar = EV_U8, .role = EV_RESERVED,
     .offset = offsetof(consolelock_locked, reserved), .count = 7},
};

static const ev_field consolelock_unlocked_fields[] = {
    {.name = "probe_num", .scalar = EV_U64, .offset = offsetof(consolelock_unlocked, probe_num), .count = 1},
};

const ev_entry consolelock_probe_entry = {
    .name = "consolelock.probe", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(consolelock_probe), .fields = consolelock_probe_fields,
    .field_count = sizeof consolelock_probe_fields / sizeof consolelock_probe_fields[0]};

const ev_entry consolelock_locked_entry = {
    .name = "consolelock.locked", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(consolelock_locked), .fields = consolelock_locked_fields,
    .field_count = sizeof consolelock_locked_fields / sizeof consolelock_locked_fields[0]};

const ev_entry consolelock_unlocked_entry = {
    .name = "consolelock.unlocked", .border = EV_EXTERNAL, .use = EV_CONSUMED,
    .fixed_bytes = sizeof(consolelock_unlocked), .fields = consolelock_unlocked_fields,
    .field_count = sizeof consolelock_unlocked_fields / sizeof consolelock_unlocked_fields[0]};

static const ev_entry *const consolelock_entries[] = {
    &consolelock_probe_entry,
    &consolelock_locked_entry,
    &consolelock_unlocked_entry,
};

const ev_catalog consolelock_library = {
    .name = "consolelock",
    .scope = EV_SCOPE_LIBRARY,
    .entries = consolelock_entries,
    .entry_count = sizeof consolelock_entries / sizeof consolelock_entries[0],
};
