#include "systems/posting/editorial/catalog/editorial_catalog.h"

static const ev_entry *const editorial_entries[] = {
    &editorial_post_drafted_entry,
    &editorial_post_stale_entry,
    &editorial_post_approved_entry,
    &editorial_post_scheduled_entry,
    &editorial_post_rejected_entry,
    &editorial_post_withdrawn_entry,
    &editorial_pub_due_entry,
    &editorial_pub_in_flight_entry,
    &editorial_pub_live_entry,
    &editorial_pub_failed_entry,
    &editorial_pub_unknown_entry,
    &editorial_pub_waits_person_entry,
    &editorial_channel_set_entry,
    &editorial_route_set_entry,
    &editorial_channel_desc_entry,
    &editorial_rejected_entry,
};

const ev_catalog editorial_catalog = {
    .name = "posting.editorial",
    .scope = EDITORIAL_SCOPE,
    .entries = editorial_entries,
    .entry_count = sizeof editorial_entries / sizeof editorial_entries[0],
    .libraries = NULL,
    .library_count = 0,
};
