#include "systems/pictures/foreign/pictures_foreign.h"

static const ev_entry *const pictures_foreign_entries[] = {
    &calendar_event_set_entry,
    &calendar_event_named_entry,
    &calendar_event_slugged_entry,
    &calendar_event_removed_entry,
    &calendar_event_content_set_entry,
    &calendar_event_images_set_entry,
    &calendar_event_series_set_entry,
    &calendar_series_set_entry,
    &calendar_series_removed_entry,
    &calendar_brand_set_entry,
    &people_added_entry,
    &people_named_entry,
    &people_email_set_entry,
    &people_removed_entry,
    &people_owners_seeded_entry,
    &editorial_posting_approver_set_entry,
    &editorial_posting_editor_set_entry,
};

const ev_catalog pictures_foreign = {
    .name = "pictures.foreign",
    .scope = EV_SCOPE_FOREIGN,
    .entries = pictures_foreign_entries,
    .entry_count = sizeof pictures_foreign_entries / sizeof pictures_foreign_entries[0],
};
