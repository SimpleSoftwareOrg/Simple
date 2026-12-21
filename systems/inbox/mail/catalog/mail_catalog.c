#include "systems/inbox/mail/catalog/mail_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"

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
    &mail_reply_draft_entry,
    &mail_reply_edit_entry,
    &mail_reply_rewrite_entry,
    &mail_reply_approve_entry,
    &mail_reply_withdraw_entry,
    &mail_reply_resolve_unknown_entry,
    &mail_set_answer_window_entry,
    &mail_reply_drafted_entry,
    &mail_reply_edited_entry,
    &mail_reply_rewritten_entry,
    &mail_reply_approved_entry,
    &mail_reply_ready_entry,
    &mail_reply_sent_entry,
    &mail_reply_failed_entry,
    &mail_reply_unknown_entry,
    &mail_reply_resolved_entry,
    &mail_reply_withdrawn_entry,
    &mail_answer_window_set_entry,
    &mail_reply_rejected_entry,
    &mail_receive_window_entry,
    &call_asked_entry,
    &call_reply_entry,
    &declare_row_entry,
    &io_blob_part_entry,
    &io_blob_close_entry,
    &mail_access_set_entry,
    &mail_thread_erased_entry,
    &mail_inbox_viewed_entry,
    &mail_inbox_answered_entry,
    &clock_wake_entry,
    &mail_setup_viewed_entry,
    &mail_recipient_blob_entry,
    &mail_send_wanted_entry,
    &mail_send_ended_entry,
    &mail_send_cancel_entry,
    &mail_reply_unsupported_entry,
    &mail_send_refused_entry,
    &mail_thread_linked_entry,
    &mail_thread_unlinked_entry,
    &mail_link_viewed_entry,
};

static const ev_catalog *const mail_libraries[] = {
    &clock_library,
    &call_library,
    &declare_library,
    &io_library,
};

const ev_catalog mail_catalog = {
    .name = "inbox.mail",
    .scope = MAIL_SCOPE,
    .entries = mail_entries,
    .entry_count = sizeof mail_entries / sizeof mail_entries[0],
    .libraries = mail_libraries,
    .library_count = sizeof mail_libraries / sizeof mail_libraries[0],
};
