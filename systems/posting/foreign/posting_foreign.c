#include "systems/posting/foreign/posting_foreign.h"

static const ev_entry *const posting_foreign_entries[] = {
    &calendar_event_set_entry,
    &calendar_event_named_entry,
    &calendar_event_slugged_entry,
    &calendar_event_removed_entry,
    &calendar_event_content_set_entry,
    &calendar_event_tickets_set_entry,
    &calendar_event_images_set_entry,
    &call_request_7_entry,
    &endpoints_verdict_entry,
    &people_added_entry,
    &people_email_set_entry,
    &people_removed_entry,
    &people_owners_seeded_entry,
    &mail_waiting_for_posting_entry,
};

const ev_catalog posting_foreign = {
    .name = "posting.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = posting_foreign_entries,
    .entry_count = sizeof posting_foreign_entries / sizeof posting_foreign_entries[0],
};
