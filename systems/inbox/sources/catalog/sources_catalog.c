#include "systems/inbox/sources/catalog/sources_catalog.h"

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/hooks/catalog/hooks_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

static const ev_entry *const sources_entries[] = {
    &sources_poll_started_entry,
    &sources_poll_ended_entry,
    &sources_offset_advanced_entry,
    &sources_chat_added_entry,
    &sources_chat_removed_entry,
    &sources_settings_set_entry,
    &sources_stopped_entry,
    &sources_rejected_entry,
    &sources_text_span_entry,
    &sources_message_ready_entry,
    &clock_tick_entry,
    &clock_wake_entry,
    &outcall_want_entry,
    &outcall_go_entry,
    &outcall_result_entry,
    &outcall_done_entry,
    &outcall_request_entry,
    &outcall_answered_entry,
    &sources_review_seen_entry,
    &sources_reviews_summary_entry,
    &sources_reviews_stopped_entry,
    &sources_reviews_settings_entry,
    &sources_reviews_page_entry,
    &sources_reviews_mark_entry,
    &io_blob_stored_entry,
    &sources_hook_received_entry,
    &sources_hook_settings_entry,
    &sources_hook_seen_entry,
    &sources_hook_ended_entry,
    &call_asked_entry,
    &call_reply_entry,
    &declare_row_entry,
    &sources_submit_settings_entry,
    &sources_submit_seen_entry,
    &sources_submit_refused_entry,
    &sources_submit_answered_entry,
    &sources_message_window_entry,
    &sources_source_enabled_set_entry,
    &sources_setup_viewed_entry,
    &outcall_request_blobs_entry,
    &outcall_answered_blobs_entry,
    &sources_recipient_blob_entry,
    &sources_send_wanted_entry,
    &sources_send_ended_entry,
    &sources_send_cancel_entry,
    &sources_reviews_target_entry,
    &sources_recipient_blob_long_entry,
    &sources_send_wanted_long_entry,
    &sources_send_wanted_page_entry,
    &hooks_received_entry,
};

static const ev_catalog *const sources_libraries[] = {
    &clock_library,
    &io_library,
    &outcall_library,
    &call_library,
    &declare_library,
    &hooks_library,
};

const ev_catalog sources_catalog = {
    .name = "inbox.sources",
    .scope = SOURCES_SCOPE,
    .entries = sources_entries,
    .entry_count = sizeof sources_entries / sizeof sources_entries[0],
    .libraries = sources_libraries,
    .library_count = sizeof sources_libraries / sizeof sources_libraries[0],
};
