#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "systems/posting/assist/catalog/assist_catalog.h"

static const ev_catalog *const assist_libraries[] = {
    &clock_library,
    &call_library,
    &declare_library,
    &io_library,
};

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
    &clock_tick_entry,
    &clock_wake_entry,
    &call_asked_entry,
    &call_reply_entry,
    &declare_row_entry,
    &assist_desk_caller_set_entry,
    &assist_desk_site_set_entry,
    &assist_desk_lease_minutes_set_entry,
    &assist_lease_renewed_entry,
    &assist_desk_audited_entry,
    &assist_setup_audited_entry,
    &io_blob_part_entry,
    &io_blob_close_entry,
    &io_blob_stored_entry,
    &assist_manual_audited_entry,
    &assist_desk_blob_audited_entry,
};

const ev_catalog assist_catalog = {
    .name = "posting.assist",
    .scope = ASSIST_SCOPE,
    .entries = assist_entries,
    .entry_count = sizeof assist_entries / sizeof assist_entries[0],
    .libraries = assist_libraries,
    .library_count = ASSIST_LIBRARIES,
};
