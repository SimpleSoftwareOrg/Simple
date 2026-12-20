#include "systems/posting/assist/catalog/assist_catalog.h"

static const ev_entry *const assist_entries[] = {
    &assist_job_opened_entry,
    &assist_job_claimed_entry,
    &assist_lease_expired_entry,
    &assist_job_reported_entry,
    &assist_rejected_entry,
    &assist_playbook_set_entry,
    &assist_manual_opened_entry,
    &assist_manual_link_recorded_entry,
    &assist_manual_closed_entry,
    &assist_manual_alerted_entry,
};

const ev_catalog assist_catalog = {
    .name = "posting.assist",
    .scope = ASSIST_SCOPE,
    .entries = assist_entries,
    .entry_count = sizeof assist_entries / sizeof assist_entries[0],
    .libraries = NULL,
    .library_count = 0,
};
