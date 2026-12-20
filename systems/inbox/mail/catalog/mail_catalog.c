#include "systems/inbox/mail/catalog/mail_catalog.h"

#include "lib/mod/clock/catalog/clock_catalog.h"

static const ev_entry *const mail_entries[] = {
    &mail_receive_message_entry,
    &mail_mark_seen_entry,
    &mail_mark_answered_entry,
    &mail_mark_dropped_entry,
    &mail_set_retention_entry,
    &mail_thread_opened_entry,
    &mail_message_received_entry,
    &mail_message_seen_entry,
    &mail_message_answered_entry,
    &mail_message_dropped_entry,
    &mail_message_removed_entry,
    &mail_retention_set_entry,
    &mail_rejected_entry,
    &clock_tick_entry,
};

static const ev_catalog *const mail_libraries[] = {
    &clock_library,
};

const ev_catalog mail_catalog = {
    .name = "inbox.mail",
    .scope = MAIL_SCOPE,
    .entries = mail_entries,
    .entry_count = sizeof mail_entries / sizeof mail_entries[0],
    .libraries = mail_libraries,
    .library_count = sizeof mail_libraries / sizeof mail_libraries[0],
};
