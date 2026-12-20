#include <stddef.h>
#include <string.h>

#include "systems/inbox/mail/inbox_ask/src/inbox_ask_internal.h"

static void inbox_ask_thunk_call_asked(const ev_view *view, const ev_head *head,
                                       const unsigned char *payload, ev_out *out) {
    call_request event;
    memcpy(&event, payload, sizeof event);
    inbox_ask_on_call_asked(view, head, &event, out);
}

static const ev_emit inbox_ask_call_asked_emits[] = {
    {.kind = MAIL_MARK_SEEN, .most = 8, .entry = &mail_mark_seen_entry},
    {.kind = MAIL_MARK_DROPPED, .most = 8, .entry = &mail_mark_dropped_entry},
    {.kind = MAIL_REPLY_DRAFT, .most = 1, .entry = &mail_reply_draft_entry},
    {.kind = MAIL_REPLY_REWRITE, .most = 1, .entry = &mail_reply_rewrite_entry},
    {.kind = MAIL_REPLY_APPROVE, .most = 1, .entry = &mail_reply_approve_entry},
    {.kind = MAIL_REPLY_WITHDRAW, .most = 1, .entry = &mail_reply_withdraw_entry},
    {.kind = MAIL_REPLY_RESOLVE_UNKNOWN, .most = 1, .entry = &mail_reply_resolve_unknown_entry},
    {.kind = MAIL_INBOX_VIEWED, .most = 1, .entry = &mail_inbox_viewed_entry},
    {.kind = MAIL_INBOX_ANSWERED, .most = 1, .entry = &mail_inbox_answered_entry},
};

static const ev_handler inbox_ask_handlers[] = {
    {.kind = MAIL_CALL_ASKED, .least = sizeof(call_request), .entry = &call_asked_entry,
     .handle = inbox_ask_thunk_call_asked, .emits = inbox_ask_call_asked_emits,
     .emit_count = sizeof inbox_ask_call_asked_emits / sizeof inbox_ask_call_asked_emits[0]},
};

static const ev_read inbox_ask_reads[] = {
    {.selector = "mail.messages", .bytes = sizeof(mail_messages_book)},
    {.selector = "mail.replies", .bytes = sizeof(mail_replies_book)},
    {.selector = "mail.inbox_roles", .bytes = sizeof(inbox_view_roles_book)},
    {.selector = "mail.inbox_access", .bytes = sizeof(inbox_view_access_book)},
    {.selector = "mail.inbox_audit", .bytes = sizeof(inbox_view_audit_book)},
};

const ev_module inbox_ask_module = {
    .name = "mail.inbox_ask",
    .handlers = inbox_ask_handlers,
    .handler_count = sizeof inbox_ask_handlers / sizeof inbox_ask_handlers[0],
    .reads = inbox_ask_reads,
    .read_count = sizeof inbox_ask_reads / sizeof inbox_ask_reads[0],
    .state_bytes = 0,
    .scratch_bytes = sizeof(inbox_ask_scratch),
};

const mail_messages_book *inbox_ask_read_messages(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(mail_messages_book));
}

const mail_replies_book *inbox_ask_read_replies(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(mail_replies_book));
}

const inbox_view_roles_book *inbox_ask_read_roles(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(inbox_view_roles_book));
}

const inbox_view_access_book *inbox_ask_read_access(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(inbox_view_access_book));
}

const inbox_view_audit_book *inbox_ask_read_audit(const ev_view *view) {
    return ev_view_state(view, 4, sizeof(inbox_view_audit_book));
}

bool inbox_ask_emit_mark_seen(ev_out *out, const mail_mark_state *event) {
    unsigned char *payload = ev_reserve(out, MAIL_MARK_SEEN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool inbox_ask_emit_mark_dropped(ev_out *out, const mail_mark_state *event) {
    unsigned char *payload = ev_reserve(out, MAIL_MARK_DROPPED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool inbox_ask_emit_reply_draft(ev_out *out, const mail_reply_draft *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_DRAFT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool inbox_ask_emit_reply_rewrite(ev_out *out, const mail_reply_rewrite *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_REWRITE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool inbox_ask_emit_reply_approve(ev_out *out, const mail_reply_approve *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_APPROVE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool inbox_ask_emit_reply_withdraw(ev_out *out, const mail_reply_withdraw *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_WITHDRAW, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool inbox_ask_emit_reply_resolve_unknown(ev_out *out, const mail_reply_resolve_unknown *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_RESOLVE_UNKNOWN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool inbox_ask_emit_inbox_viewed(ev_out *out, const mail_inbox_viewed *event) {
    unsigned char *payload = ev_reserve(out, MAIL_INBOX_VIEWED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool inbox_ask_emit_inbox_answered(ev_out *out, const mail_inbox_answered *event) {
    unsigned char *payload = ev_reserve(out, MAIL_INBOX_ANSWERED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
