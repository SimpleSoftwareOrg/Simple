#include "systems/house/foreign/house_foreign.h"

static const ev_entry *const house_foreign_entries[] = {
    &call_request_6_entry,
    &endpoints_verdict_entry,
    &notify_opened_entry,
    &notify_rejected_entry,
    &people_added_entry,
    &people_named_entry,
    &people_email_set_entry,
    &people_removed_entry,
    &people_owners_seeded_entry,
    &calendar_event_set_entry,
    &calendar_event_named_entry,
    &calendar_event_slugged_entry,
    &calendar_event_removed_entry,
    &calendar_series_set_entry,
    &calendar_event_series_set_entry,
    &calendar_series_removed_entry,
    &staff_contracts_role_set_entry,
    &notify_raise_entry,
};

const ev_catalog house_foreign = {
    .name = "house.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = house_foreign_entries,
    .entry_count = sizeof house_foreign_entries / sizeof house_foreign_entries[0],
};
