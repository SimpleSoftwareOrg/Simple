#include "lib/mod/stepguard/catalog/stepguard_catalog.h"

static const ev_field stepguard_many_fields[] = {
    {.name = "since_us", .scalar = EV_I64, .offset = offsetof(stepguard_many, since_us), .count = 1},
    {.name = "count", .scalar = EV_U32, .offset = offsetof(stepguard_many, count), .count = 1},
    {.name = "reason", .scalar = EV_U16, .offset = offsetof(stepguard_many, reason), .count = 1},
    {.name = "module", .scalar = EV_U16, .offset = offsetof(stepguard_many, module), .count = 1},
    {.name = "kind", .scalar = EV_U16, .offset = offsetof(stepguard_many, kind), .count = 1},
    {.name = "emit_kind", .scalar = EV_U16, .offset = offsetof(stepguard_many, emit_kind), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(stepguard_many, reserved), .count = 1},
};

static const ev_field stepguard_quiet_fields[] = {
    {.name = "last_us", .scalar = EV_I64, .offset = offsetof(stepguard_quiet, last_us), .count = 1},
    {.name = "count", .scalar = EV_U32, .offset = offsetof(stepguard_quiet, count), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(stepguard_quiet, reserved), .count = 1},
};

const ev_entry stepguard_many_entry = {
    .name = "stepguard.many", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(stepguard_many),
    .fields = stepguard_many_fields, .field_count = sizeof stepguard_many_fields / sizeof stepguard_many_fields[0]};

const ev_entry stepguard_quiet_entry = {
    .name = "stepguard.quiet", .border = EV_EXTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(stepguard_quiet),
    .fields = stepguard_quiet_fields, .field_count = sizeof stepguard_quiet_fields / sizeof stepguard_quiet_fields[0]};

static const ev_entry *const stepguard_entries[] = {&stepguard_many_entry, &stepguard_quiet_entry};

const ev_catalog stepguard_library = {
    .name = "stepguard",
    .scope = EV_SCOPE_LIBRARY,
    .entries = stepguard_entries,
    .entry_count = sizeof stepguard_entries / sizeof stepguard_entries[0],
};
