#include "systems/factory_work/foreign/factory_foreign.h"

static const ev_entry *const factory_foreign_entries[] = {&call_request_1_entry, &endpoints_verdict_entry};

const ev_catalog factory_foreign = {
    .name = "factory.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = factory_foreign_entries,
    .entry_count = sizeof factory_foreign_entries / sizeof factory_foreign_entries[0],
};
