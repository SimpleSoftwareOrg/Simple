#include <stddef.h>
#include <string.h>

#include "systems/inbox/mail/mail_link/src/mail_link_internal.h"


static void mail_link_thunk_call_asked(const ev_view *view, const ev_head *head,
                                       const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    mail_link_on_call_asked(view, head, &event, out);
}

static void mail_link_audit_thunk_viewed(void *state, const ev_head *head, const unsigned char *payload) {
    mail_link_viewed event;
    memcpy(&event, payload, sizeof event);
    mail_link_audit_on_viewed(state, head, &event);
}

static const ev_emit mail_link_call_asked_emits[] = {
    {.kind = MAIL_THREAD_LINKED, .most = 1, .entry = &mail_thread_linked_entry},
    {.kind = MAIL_THREAD_UNLINKED, .most = 1, .entry = &mail_thread_unlinked_entry},
    {.kind = MAIL_LINK_VIEWED, .most = 1, .entry = &mail_link_viewed_entry},
    {.kind = MAIL_CALL_REPLY, .most = 1, .entry = &call_reply_entry},
};

static const ev_handler mail_link_handlers[] = {
    {.kind = MAIL_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = mail_link_thunk_call_asked, .emits = mail_link_call_asked_emits,
     .emit_count = sizeof mail_link_call_asked_emits / sizeof mail_link_call_asked_emits[0]},
};

static const ev_fold mail_link_audit_folds[] = {
    {.kind = MAIL_LINK_VIEWED, .least = sizeof(mail_link_viewed), .entry = &mail_link_viewed_entry,
     .fold = mail_link_audit_thunk_viewed},
};

static const ev_selector mail_link_selectors[] = {
    {.name = "mail.link_audit", .offset = offsetof(mail_link_state, audit),
     .bytes = sizeof(mail_link_audit_book), .folds = mail_link_audit_folds,
     .fold_count = sizeof mail_link_audit_folds / sizeof mail_link_audit_folds[0]},
};

static const ev_read mail_link_reads[] = {
    {.selector = "mail.messages", .bytes = sizeof(mail_messages_book)},
    {.selector = "mail.inbox_roles", .bytes = sizeof(inbox_view_roles_book)},
    {.selector = "mail.inbox_access", .bytes = sizeof(inbox_view_access_book)},
    {.selector = "mail.link_audit", .bytes = sizeof(mail_link_audit_book)},
};

const ev_module mail_link_module = {
    .name = "mail.mail_link",
    .handlers = mail_link_handlers,
    .handler_count = sizeof mail_link_handlers / sizeof mail_link_handlers[0],
    .reads = mail_link_reads,
    .read_count = sizeof mail_link_reads / sizeof mail_link_reads[0],
    .selectors = mail_link_selectors,
    .selector_count = sizeof mail_link_selectors / sizeof mail_link_selectors[0],
    .state_bytes = sizeof(mail_link_state),
    .scratch_bytes = sizeof(mail_link_scratch),
};

const mail_messages_book *mail_link_read_messages(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(mail_messages_book));
}

const inbox_view_roles_book *mail_link_read_roles(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(inbox_view_roles_book));
}

const inbox_view_access_book *mail_link_read_access(const ev_view *view) {
    enum { row = 2 }; return ev_view_state(view, row, sizeof(inbox_view_access_book));
}

const mail_link_audit_book *mail_link_read_audit(const ev_view *view) {
    enum { row = 3 }; return ev_view_state(view, row, sizeof(mail_link_audit_book));
}

bool mail_link_emit_thread_linked(ev_out *out, const mail_thread_linked *event) {
    unsigned char *payload = ev_reserve(out, MAIL_THREAD_LINKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_link_emit_thread_unlinked(ev_out *out, const mail_thread_unlinked *event) {
    unsigned char *payload = ev_reserve(out, MAIL_THREAD_UNLINKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

void mail_link_emit_viewed(ev_out *out, const mail_link_viewed *event) {
    unsigned char *payload = ev_reserve(out, MAIL_LINK_VIEWED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}

unsigned char *mail_link_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, MAIL_CALL_REPLY, CALL_REPLY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
