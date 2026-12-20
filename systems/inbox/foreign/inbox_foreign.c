#include "systems/inbox/foreign/inbox_foreign.h"

static const ev_entry *const inbox_foreign_entries[] = {
    &call_request_8_entry,
    &endpoints_verdict_entry,
    &people_added_entry,
    &people_named_entry,
    &people_email_set_entry,
    &people_removed_entry,
    &people_owners_seeded_entry,
};

const ev_catalog inbox_foreign = {
    .name = "inbox.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = inbox_foreign_entries,
    .entry_count = sizeof inbox_foreign_entries / sizeof inbox_foreign_entries[0],
};
