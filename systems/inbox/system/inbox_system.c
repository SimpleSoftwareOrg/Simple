#include "systems/inbox/system/inbox_system.h"

#include "lib/mod/call/call.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/hooks/catalog/hooks_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/mail/inbox_ask/inbox_ask.h"
#include "systems/inbox/mail/inbox_setup/inbox_setup.h"
#include "systems/inbox/mail/inbox_view/inbox_view.h"
#include "systems/inbox/mail/mail_actor/mail_actor.h"
#include "systems/inbox/mail/mail_bridge/mail_bridge.h"
#include "systems/inbox/mail/mail_link/mail_link.h"
#include "systems/inbox/mail/messages/messages.h"
#include "systems/inbox/mail/replies/replies.h"
#include "systems/inbox/mail/waiting_summary/waiting_summary.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"
#include "systems/inbox/sources/hooks_in/hooks_in.h"
#include "systems/inbox/sources/hooks_send/hooks_send.h"
#include "systems/inbox/sources/reviews_in/reviews_in.h"
#include "systems/inbox/sources/reviews_send/reviews_send.h"
#include "systems/inbox/sources/sources_setup/sources_setup.h"
#include "systems/inbox/sources/submit_ask/submit_ask.h"
#include "systems/inbox/sources/telegram_in/telegram_in.h"
#include "systems/inbox/sources/telegram_send/telegram_send.h"

static messages_state inbox_messages_state;
static replies_state inbox_replies_state;
static inbox_view_state inbox_mail_view_state;
static inbox_setup_state inbox_mail_setup_state;
static declare_state inbox_mail_declare_state;
static call_state inbox_mail_call_state;
static mail_actor_state inbox_mail_actor_state;
static mail_link_state inbox_mail_link_state;
static mail_bridge_state inbox_mail_bridge_state;
static waiting_summary_state inbox_waiting_summary_state;
static telegram_in_state inbox_telegram_in_state;
static reviews_in_state inbox_reviews_in_state;
static hooks_in_state inbox_hooks_in_state;
static outcall_state inbox_outcall_state;
static submit_ask_state inbox_submit_ask_state;
static sources_setup_state inbox_sources_setup_state;
static declare_state inbox_sources_declare_state;
static call_state inbox_sources_call_state;
static telegram_send_state inbox_telegram_send_state;
static reviews_send_state inbox_reviews_send_state;
static hooks_send_state inbox_hooks_send_state;

static const telegram_in_state inbox_telegram_in_initial = {.poll = {.disabled = 1}};
static const reviews_in_state inbox_reviews_in_initial = {.poll = {.tick_seen = 2}};
static const hooks_in_state inbox_hooks_in_initial = {.book = {.disabled = 1}};
static const sources_setup_state inbox_sources_setup_initial = {.config = {.disabled = {1, 1, 1, 1}}};

static const outcall_state inbox_outcall_initial = {
    .blobs = {.system = INBOX_SYSTEM_NUMBER},
};

static const declare_state inbox_mail_declare_initial = {
    .table = {.tools = mail_inbox_rows, .tool_count = MAIL_INBOX_TOOLS},
    .progress = {.own = {.system = INBOX_SYSTEM_NUMBER, .slot = INBOX_MAIL_SLOT}},
};

static const declare_state inbox_sources_declare_initial = {
    .table = {.tools = sources_submit_rows, .tool_count = SOURCES_SUBMIT_TOOLS},
    .progress = {.own = {.system = INBOX_SYSTEM_NUMBER, .slot = INBOX_SOURCES_SLOT}},
};

static const ev_instance inbox_mail_instances[INBOX_MAIL_INSTANCES] = {
    {.module = &messages_module, .state = &inbox_messages_state, .state_bytes = sizeof inbox_messages_state},
    {.module = &replies_module, .state = &inbox_replies_state, .state_bytes = sizeof inbox_replies_state},
    {.module = &inbox_view_module, .state = &inbox_mail_view_state,
     .state_bytes = sizeof inbox_mail_view_state},
    {.module = &inbox_ask_module},
    {.module = &inbox_setup_module, .state = &inbox_mail_setup_state,
     .state_bytes = sizeof inbox_mail_setup_state},
    {.module = &declare_module, .state = &inbox_mail_declare_state,
     .initial = &inbox_mail_declare_initial, .state_bytes = sizeof inbox_mail_declare_state},
    {.module = &call_8_module, .state = &inbox_mail_call_state,
     .state_bytes = sizeof inbox_mail_call_state},
    {.module = &mail_actor_module, .state = &inbox_mail_actor_state,
     .state_bytes = sizeof inbox_mail_actor_state},
    {.module = &mail_link_module, .state = &inbox_mail_link_state,
     .state_bytes = sizeof inbox_mail_link_state},
    {.module = &mail_bridge_module, .state = &inbox_mail_bridge_state,
     .state_bytes = sizeof inbox_mail_bridge_state},
    {.module = &waiting_summary_module, .state = &inbox_waiting_summary_state,
     .state_bytes = sizeof inbox_waiting_summary_state},
};

static const ev_instance inbox_sources_instances[INBOX_SOURCES_INSTANCES] = {
    {.module = &telegram_in_module, .state = &inbox_telegram_in_state, .initial = &inbox_telegram_in_initial,
     .state_bytes = sizeof inbox_telegram_in_state},
    {.module = &reviews_in_module, .state = &inbox_reviews_in_state, .initial = &inbox_reviews_in_initial,
     .state_bytes = sizeof inbox_reviews_in_state},
    {.module = &hooks_in_module, .state = &inbox_hooks_in_state, .initial = &inbox_hooks_in_initial,
     .state_bytes = sizeof inbox_hooks_in_state},
    {.module = &outcall_module, .state = &inbox_outcall_state, .initial = &inbox_outcall_initial,
     .state_bytes = sizeof inbox_outcall_state},
    {.module = &submit_ask_module, .state = &inbox_submit_ask_state,
     .state_bytes = sizeof inbox_submit_ask_state},
    {.module = &sources_setup_module, .state = &inbox_sources_setup_state,
     .initial = &inbox_sources_setup_initial, .state_bytes = sizeof inbox_sources_setup_state},
    {.module = &declare_module, .state = &inbox_sources_declare_state,
     .initial = &inbox_sources_declare_initial, .state_bytes = sizeof inbox_sources_declare_state},
    {.module = &call_8_module, .state = &inbox_sources_call_state,
     .state_bytes = sizeof inbox_sources_call_state},
    {.module = &telegram_send_module, .state = &inbox_telegram_send_state,
     .state_bytes = sizeof inbox_telegram_send_state},
    {.module = &reviews_send_module, .state = &inbox_reviews_send_state,
     .state_bytes = sizeof inbox_reviews_send_state},
    {.module = &hooks_send_module, .state = &inbox_hooks_send_state,
     .state_bytes = sizeof inbox_hooks_send_state},
};

static const ev_subsystem inbox_subsystems[] = {
    {.name = "mail", .catalog = &mail_catalog, .instances = inbox_mail_instances,
     .instance_count = INBOX_MAIL_INSTANCES},
    {.name = "sources", .catalog = &sources_catalog, .instances = inbox_sources_instances,
     .instance_count = INBOX_SOURCES_INSTANCES},
};

static const ev_kind_ref inbox_inputs[INBOX_INPUT_COUNT] = {
    {MAIL_RECEIVE_MESSAGE, &mail_receive_message_entry},
    {MAIL_MARK_SEEN, &mail_mark_seen_entry},
    {MAIL_MARK_ANSWERED, &mail_mark_answered_entry},
    {MAIL_MARK_DROPPED, &mail_mark_dropped_entry},
    {MAIL_SET_RETENTION, &mail_set_retention_entry},
    {MAIL_CLOCK_TICK, &clock_tick_entry},
    {MAIL_REPLY_DRAFT, &mail_reply_draft_entry},
    {MAIL_REPLY_EDIT, &mail_reply_edit_entry},
    {MAIL_REPLY_REWRITE, &mail_reply_rewrite_entry},
    {MAIL_REPLY_APPROVE, &mail_reply_approve_entry},
    {MAIL_REPLY_WITHDRAW, &mail_reply_withdraw_entry},
    {MAIL_REPLY_RESOLVE_UNKNOWN, &mail_reply_resolve_unknown_entry},
    {MAIL_SET_ANSWER_WINDOW, &mail_set_answer_window_entry},
    {MAIL_REPLY_SENT, &mail_reply_sent_entry},
    {MAIL_REPLY_FAILED, &mail_reply_failed_entry},
    {MAIL_REPLY_UNKNOWN, &mail_reply_unknown_entry},
    {SOURCES_CLOCK_TICK, &clock_tick_entry},
    {SOURCES_OUTCALL_ANSWERED, &outcall_answered_entry},
    {SOURCES_IO_BLOB_STORED, &io_blob_stored_entry},
    {SOURCES_CHAT_ADDED, &sources_chat_added_entry},
    {SOURCES_CHAT_REMOVED, &sources_chat_removed_entry},
    {SOURCES_SETTINGS_SET, &sources_settings_set_entry},
    {SOURCES_REVIEWS_SETTINGS, &sources_reviews_settings_entry},
    {SOURCES_HOOKS_RECEIVED, &hooks_received_entry},
    {SOURCES_HOOK_SETTINGS, &sources_hook_settings_entry},
    {SOURCES_SUBMIT_SETTINGS, &sources_submit_settings_entry},
    {MAIL_RECEIVE_WINDOW, &mail_receive_window_entry},
    {MAIL_ACCESS_SET, &mail_access_set_entry},
    {MAIL_THREAD_ERASED, &mail_thread_erased_entry},
    {MAIL_RECIPIENT_BLOB, &mail_recipient_blob_entry},
    {MAIL_SEND_ENDED, &mail_send_ended_entry},
    {SOURCES_SEND_WANTED, &sources_send_wanted_entry},
    {SOURCES_SEND_CANCEL, &sources_send_cancel_entry},
    {SOURCES_OUTCALL_ANSWERED_BLOBS, &outcall_answered_blobs_entry},
    {SOURCES_REVIEWS_TARGET, &sources_reviews_target_entry},
    {MAIL_RECIPIENT_BLOB_LONG, &mail_recipient_blob_long_entry},
    {SOURCES_SEND_WANTED_LONG, &sources_send_wanted_long_entry},
    {SOURCES_SEND_WANTED_PAGE, &sources_send_wanted_page_entry},
    {MAIL_IO_BLOB_STORED, &io_blob_stored_entry},
};

static const ev_kind_ref inbox_outlets[INBOX_OUTLET_COUNT] = {
    {SOURCES_OUTCALL_REQUEST, &outcall_request_entry},
    {SOURCES_CLOCK_WAKE, &clock_wake_entry},
    {SOURCES_MESSAGE_READY, &sources_message_ready_entry},
    {SOURCES_POLL_STARTED, &sources_poll_started_entry},
    {SOURCES_POLL_ENDED, &sources_poll_ended_entry},
    {SOURCES_TEXT_SPAN, &sources_text_span_entry},
    {SOURCES_REVIEW_SEEN, &sources_review_seen_entry},
    {MAIL_REPLY_READY, &mail_reply_ready_entry},
    {SOURCES_SUBMIT_ANSWERED, &sources_submit_answered_entry},
    {SOURCES_MESSAGE_WINDOW, &sources_message_window_entry},
    {MAIL_IO_BLOB_PART, &io_blob_part_entry},
    {MAIL_IO_BLOB_CLOSE, &io_blob_close_entry},
    {MAIL_CLOCK_WAKE, &clock_wake_entry},
    {MAIL_SEND_WANTED, &mail_send_wanted_entry},
    {MAIL_SEND_CANCEL, &mail_send_cancel_entry},
    {MAIL_SEND_REFUSED, &mail_send_refused_entry},
    {MAIL_REPLY_UNSUPPORTED, &mail_reply_unsupported_entry},
    {SOURCES_RECIPIENT_BLOB, &sources_recipient_blob_entry},
    {SOURCES_SEND_ENDED, &sources_send_ended_entry},
    {SOURCES_OUTCALL_REQUEST_BLOBS, &outcall_request_blobs_entry},
    {SOURCES_RECIPIENT_BLOB_LONG, &sources_recipient_blob_long_entry},
    {MAIL_SEND_WANTED_LONG, &mail_send_wanted_long_entry},
    {MAIL_SEND_WANTED_PAGE, &mail_send_wanted_page_entry},
    {MAIL_WAITING_SUMMARY, &mail_waiting_summary_entry},
    {MAIL_WAITING_FOR_POSTING, &mail_waiting_for_posting_entry},
};

const ev_system inbox_system = {
    .name = "inbox",
    .subsystems = inbox_subsystems,
    .subsystem_count = sizeof inbox_subsystems / sizeof inbox_subsystems[0],
    .foreign = &inbox_foreign,
    .shared = NULL,
    .shared_count = 0,
    .inputs = inbox_inputs,
    .input_count = INBOX_INPUT_COUNT,
    .outlets = inbox_outlets,
    .outlet_count = INBOX_OUTLET_COUNT,
    .step_bytes = INBOX_STEP_BYTES,
    .inbox_bytes = INBOX_INBOX_BYTES,
    .inbox_inputs = INBOX_INBOX_INPUTS,
};

uint32_t inbox_blob_fate(const void *context, const unsigned char *hash) {
    uint32_t msg_fate = mail_messages_blob_fate(&inbox_messages_state.book, hash);
    uint32_t rep_fate = mail_replies_blob_fate(&inbox_replies_state.book, hash);
    (void)context;
    if (msg_fate == MAIL_FATE_PRESENT || rep_fate == MAIL_FATE_PRESENT) return MAIL_FATE_PRESENT;
    if (msg_fate == MAIL_FATE_REMOVED || rep_fate == MAIL_FATE_REMOVED) return MAIL_FATE_REMOVED;
    return MAIL_FATE_UNKNOWN;
}
