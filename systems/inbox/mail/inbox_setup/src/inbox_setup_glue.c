#include <stddef.h>
#include <string.h>

#include "systems/inbox/mail/inbox_setup/src/inbox_setup_internal.h"


static void inbox_setup_thunk_call_asked(const ev_view *view, const ev_head *head,
                                         const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    inbox_setup_on_call_asked(view, head, &event, out);
}

static void inbox_setup_audit_thunk_viewed(void *state, const ev_head *head, const unsigned char *payload) {
    mail_setup_viewed event;
    memcpy(&event, payload, sizeof event);
    inbox_setup_audit_on_viewed(state, head, &event);
}

static const ev_emit inbox_setup_call_asked_emits[] = {
    {.kind = MAIL_ACCESS_SET, .most = 1, .entry = &mail_access_set_entry},
    {.kind = MAIL_ANSWER_WINDOW_SET, .most = 1, .entry = &mail_answer_window_set_entry},
    {.kind = MAIL_RETENTION_SET, .most = 1, .entry = &mail_retention_set_entry},
    {.kind = MAIL_THREAD_ERASED, .most = 1, .entry = &mail_thread_erased_entry},
    {.kind = MAIL_MESSAGE_REMOVED, .most = INBOX_SETUP_ERASE_BATCH, .entry = &mail_message_removed_entry},
    {.kind = MAIL_SETUP_VIEWED, .most = 1, .entry = &mail_setup_viewed_entry},
    {.kind = MAIL_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler inbox_setup_handlers[] = {
    {.kind = MAIL_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = inbox_setup_thunk_call_asked, .emits = inbox_setup_call_asked_emits,
     .emit_count = sizeof inbox_setup_call_asked_emits / sizeof inbox_setup_call_asked_emits[0]},
};

static const ev_fold inbox_setup_audit_folds[] = {
    {.kind = MAIL_SETUP_VIEWED, .least = sizeof(mail_setup_viewed), .entry = &mail_setup_viewed_entry,
     .fold = inbox_setup_audit_thunk_viewed},
};

static const ev_selector inbox_setup_selectors[] = {
    {.name = "mail.inbox_setup_audit", .offset = offsetof(inbox_setup_state, audit),
     .bytes = sizeof(inbox_setup_audit_book), .folds = inbox_setup_audit_folds,
     .fold_count = sizeof inbox_setup_audit_folds / sizeof inbox_setup_audit_folds[0]},
};

static const ev_read inbox_setup_reads[] = {
    {.selector = "mail.messages", .bytes = sizeof(mail_messages_book)},
    {.selector = "mail.replies", .bytes = sizeof(mail_replies_book)},
    {.selector = "mail.inbox_roles", .bytes = sizeof(inbox_view_roles_book)},
    {.selector = "mail.inbox_access", .bytes = sizeof(inbox_view_access_book)},
    {.selector = "mail.inbox_setup_audit", .bytes = sizeof(inbox_setup_audit_book)},
};

const ev_module inbox_setup_module = {
    .name = "mail.inbox_setup",
    .handlers = inbox_setup_handlers,
    .handler_count = sizeof inbox_setup_handlers / sizeof inbox_setup_handlers[0],
    .reads = inbox_setup_reads,
    .read_count = sizeof inbox_setup_reads / sizeof inbox_setup_reads[0],
    .selectors = inbox_setup_selectors,
    .selector_count = sizeof inbox_setup_selectors / sizeof inbox_setup_selectors[0],
    .state_bytes = sizeof(inbox_setup_state),
    .scratch_bytes = sizeof(inbox_setup_scratch),
};

const mail_messages_book *inbox_setup_read_messages(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(mail_messages_book));
}

const mail_replies_book *inbox_setup_read_replies(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(mail_replies_book));
}

const inbox_view_roles_book *inbox_setup_read_roles(const ev_view *view) {
    enum { row = 2 }; return ev_view_state(view, row, sizeof(inbox_view_roles_book));
}

const inbox_view_access_book *inbox_setup_read_access(const ev_view *view) {
    enum { row = 3 }; return ev_view_state(view, row, sizeof(inbox_view_access_book));
}

const inbox_setup_audit_book *inbox_setup_read_audit(const ev_view *view) {
    enum { row = 4 }; return ev_view_state(view, row, sizeof(inbox_setup_audit_book));
}

bool inbox_setup_emit_access_set(ev_out *out, const mail_access_set *event) {
    unsigned char *payload = ev_reserve(out, MAIL_ACCESS_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool inbox_setup_emit_window_set(ev_out *out, const mail_answer_window_set *event) {
    unsigned char *payload = ev_reserve(out, MAIL_ANSWER_WINDOW_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool inbox_setup_emit_retention_set(ev_out *out, const mail_retention_set *event) {
    unsigned char *payload = ev_reserve(out, MAIL_RETENTION_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

void inbox_setup_emit_thread_erased(ev_out *out, const mail_thread_erased *event) {
    unsigned char *payload = ev_reserve(out, MAIL_THREAD_ERASED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

bool inbox_setup_emit_message_removed(ev_out *out, const mail_message_removed *event) {
    unsigned char *payload = ev_reserve(out, MAIL_MESSAGE_REMOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

void inbox_setup_emit_viewed(ev_out *out, const mail_setup_viewed *event) {
    unsigned char *payload = ev_reserve(out, MAIL_SETUP_VIEWED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

unsigned char *inbox_setup_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MAIL_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
