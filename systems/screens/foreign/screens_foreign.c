#include "systems/screens/foreign/screens_foreign.h"

static const ev_entry *const screens_foreign_entries[] = {
    &call_request_9_entry,
    &endpoints_verdict_entry,
    &people_added_entry,
    &people_named_entry,
    &people_email_set_entry,
    &people_removed_entry,
    &people_owners_seeded_entry,
};

const ev_catalog screens_foreign = {
    .name = "screens.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = screens_foreign_entries,
    .entry_count = sizeof screens_foreign_entries / sizeof screens_foreign_entries[0],
};
