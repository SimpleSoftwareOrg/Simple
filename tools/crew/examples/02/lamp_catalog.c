#include "lib/mod/clock/catalog/clock_catalog.h"
#include "tools/crew/examples/02/lamp_catalog.h"

static const ev_field turned_fields[] = {
    {.name = "lamp", .scalar = EV_U32, .offset = offsetof(lamp_turned, lamp), .count = 1, .bounded = true, .low = 1, .high = LAMP_COUNT},
    {.name = "state", .scalar = EV_U32, .offset = offsetof(lamp_turned, state), .count = 1, .bounded = true, .low = LAMP_OFF, .high = LAMP_ON},
};

static const ev_field asked_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(lamp_asked, ticket), .count = 1},
    {.name = "lamp", .scalar = EV_U64, .offset = offsetof(lamp_asked, lamp), .count = 1},
};

static const ev_field told_fields[] = {
    {.name = "ticket", .scalar = EV_U64, .offset = offsetof(lamp_told, ticket), .count = 1},
    {.name = "lamp", .scalar = EV_U64, .offset = offsetof(lamp_told, lamp), .count = 1},
    {.name = "state", .scalar = EV_U64, .offset = offsetof(lamp_told, state), .count = 1, .bounded = true, .low = LAMP_UNKNOWN, .high = LAMP_ON},
};

static const ev_field quiet_fields[] = {{.name = "after_s", .scalar = EV_U64, .offset = offsetof(lamp_quiet, after_s), .count = 1}};

const ev_entry lamp_turned_entry = {.name = "lamp.turned", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(lamp_turned),
                                    .fields = turned_fields, .field_count = sizeof turned_fields / sizeof turned_fields[0]};

const ev_entry lamp_asked_entry = {.name = "lamp.asked", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(lamp_asked),
                                   .fields = asked_fields, .field_count = sizeof asked_fields / sizeof asked_fields[0]};

const ev_entry lamp_told_entry = {.name = "lamp.told", .border = EV_INTERNAL, .use = EV_RECORDED_ONLY, .fixed_bytes = sizeof(lamp_told),
                                  .fields = told_fields, .field_count = sizeof told_fields / sizeof told_fields[0]};

const ev_entry lamp_quiet_entry = {.name = "lamp.quiet", .border = EV_INTERNAL, .use = EV_CONSUMED, .fixed_bytes = sizeof(lamp_quiet),
                                   .fields = quiet_fields, .field_count = sizeof quiet_fields / sizeof quiet_fields[0]};

static const ev_entry *const lamp_entries[] = {&lamp_turned_entry, &lamp_asked_entry, &lamp_told_entry,
                                               &lamp_quiet_entry,  &clock_tick_entry, &clock_wake_entry};

static const ev_catalog *const lamp_libraries[] = {&clock_library};

const ev_catalog lamp_catalog = {.name = "example.lamp", .scope = EV_SCOPE_FIRST_SUBSYSTEM, .entries = lamp_entries,
                                 .entry_count = sizeof lamp_entries / sizeof lamp_entries[0], .libraries = lamp_libraries,
                                 .library_count = sizeof lamp_libraries / sizeof lamp_libraries[0]};
