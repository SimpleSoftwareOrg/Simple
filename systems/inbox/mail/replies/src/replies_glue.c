#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/mail/replies/src/replies_internal.h"

static void replies_thunk_draft(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    mail_reply_draft event;
    memcpy(&event, payload, sizeof event);
    replies_on_draft(view, head, &event, out);
}

static void replies_thunk_edit(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    mail_reply_edit event;
    memcpy(&event, payload, sizeof event);
    replies_on_edit(view, head, &event, out);
}

static void replies_thunk_rewrite(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    mail_reply_rewrite event;
    memcpy(&event, payload, sizeof event);
    replies_on_rewrite(view, head, &event, out);
}

static void replies_thunk_approve(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    mail_reply_approve event;
    memcpy(&event, payload, sizeof event);
    replies_on_approve(view, head, &event, out);
}

static void replies_thunk_withdraw(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    mail_reply_withdraw event;
    memcpy(&event, payload, sizeof event);
    replies_on_withdraw(view, head, &event, out);
}

static void replies_thunk_resolve_unknown(const ev_view *view, const ev_head *head,
                                          const unsigned char *payload, ev_out *out) {
    mail_reply_resolve_unknown event;
    memcpy(&event, payload, sizeof event);
    replies_on_resolve_unknown(view, head, &event, out);
}

static void replies_thunk_set_window(const ev_view *view, const ev_head *head,
                                     const unsigned char *payload, ev_out *out) {
    mail_answer_window_set event;
    memcpy(&event, payload, sizeof event);
    replies_on_set_window(view, head, &event, out);
}

static void replies_thunk_reply_sent(const ev_view *view, const ev_head *head,
                                     const unsigned char *payload, ev_out *out) {
    mail_reply_sent event;
    memcpy(&event, payload, sizeof event);
    replies_on_reply_sent(view, head, &event, out);
}

static void replies_thunk_tick(const ev_view *view, const ev_head *head,
                               const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    replies_on_tick(view, head, &event, out);
}

static void replies_book_thunk_thread_opened(void *state, const ev_head *head, const unsigned char *payload) {
    mail_thread_opened event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_thread_opened(state, head, &event);
}

static void replies_book_thunk_message_received(void *state, const ev_head *head, const unsigned char *payload) {
    mail_message_received event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_message_received(state, head, &event);
}

static void replies_book_thunk_message_answered(void *state, const ev_head *head, const unsigned char *payload) {
    mail_state_changed event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_message_answered(state, head, &event);
}

static void replies_book_thunk_message_dropped(void *state, const ev_head *head, const unsigned char *payload) {
    mail_state_changed event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_message_dropped(state, head, &event);
}

static void replies_book_thunk_message_removed(void *state, const ev_head *head, const unsigned char *payload) {
    mail_message_removed event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_message_removed(state, head, &event);
}

static void replies_book_thunk_reply_drafted(void *state, const ev_head *head, const unsigned char *payload) {
    mail_reply_drafted event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_reply_drafted(state, head, &event);
}

static void replies_book_thunk_reply_edited(void *state, const ev_head *head, const unsigned char *payload) {
    mail_reply_revised event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_reply_edited(state, head, &event);
}

static void replies_book_thunk_reply_rewritten(void *state, const ev_head *head, const unsigned char *payload) {
    mail_reply_revised event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_reply_rewritten(state, head, &event);
}

static void replies_book_thunk_reply_approved(void *state, const ev_head *head, const unsigned char *payload) {
    mail_reply_approved event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_reply_approved(state, head, &event);
}

static void replies_book_thunk_reply_ready(void *state, const ev_head *head, const unsigned char *payload) {
    mail_reply_ready event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_reply_ready(state, head, &event);
}

static void replies_book_thunk_reply_unsupported(void *state, const ev_head *head,
                                                 const unsigned char *payload) {
    mail_reply_unsupported event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_reply_unsupported(state, head, &event);
}

static void replies_book_thunk_reply_sent(void *state, const ev_head *head, const unsigned char *payload) {
    mail_reply_sent event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_reply_sent(state, head, &event);
}

static void replies_book_thunk_reply_failed(void *state, const ev_head *head, const unsigned char *payload) {
    mail_reply_failed event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_reply_failed(state, head, &event);
}

static void replies_book_thunk_reply_unknown(void *state, const ev_head *head, const unsigned char *payload) {
    mail_reply_unknown event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_reply_unknown(state, head, &event);
}

static void replies_book_thunk_reply_resolved(void *state, const ev_head *head, const unsigned char *payload) {
    mail_reply_resolved event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_reply_resolved(state, head, &event);
}

static void replies_book_thunk_reply_withdrawn(void *state, const ev_head *head, const unsigned char *payload) {
    mail_reply_withdrawn event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_reply_withdrawn(state, head, &event);
}

static void replies_book_thunk_answer_window_set(void *state, const ev_head *head, const unsigned char *payload) {
    mail_answer_window_set event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_answer_window_set(state, head, &event);
}

static void replies_book_thunk_reply_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    mail_reply_rejected event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_reply_rejected(state, head, &event);
}

static void replies_book_thunk_receive_message(void *state, const ev_head *head, const unsigned char *payload) {
    mail_receive_message event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_receive_message(state, head, &event);
}

static void replies_book_thunk_receive_window(void *state, const ev_head *head, const unsigned char *payload) {
    mail_receive_window event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_receive_window(state, head, &event);
}

static void replies_book_thunk_retention_set(void *state, const ev_head *head, const unsigned char *payload) {
    mail_retention_set event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_retention_set(state, head, &event);
}

static void replies_book_thunk_thread_erased(void *state, const ev_head *head, const unsigned char *payload) {
    mail_thread_erased event;
    memcpy(&event, payload, sizeof event);
    replies_book_on_thread_erased(state, head, &event);
}

static const ev_emit replies_draft_emits[] = {
    {.kind = MAIL_REPLY_DRAFTED, .most = 1, .entry = &mail_reply_drafted_entry},
    {.kind = MAIL_REPLY_REJECTED, .most = 1, .entry = &mail_reply_rejected_entry},
};

static const ev_emit replies_edit_emits[] = {
    {.kind = MAIL_REPLY_EDITED, .most = 1, .entry = &mail_reply_edited_entry},
    {.kind = MAIL_REPLY_REJECTED, .most = 1, .entry = &mail_reply_rejected_entry},
};

static const ev_emit replies_rewrite_emits[] = {
    {.kind = MAIL_REPLY_REWRITTEN, .most = 1, .entry = &mail_reply_rewritten_entry},
    {.kind = MAIL_REPLY_REJECTED, .most = 1, .entry = &mail_reply_rejected_entry},
};

static const ev_emit replies_approve_emits[] = {
    {.kind = MAIL_REPLY_APPROVED, .most = 1, .entry = &mail_reply_approved_entry},
    {.kind = MAIL_REPLY_READY, .most = 1, .entry = &mail_reply_ready_entry},
    {.kind = MAIL_MESSAGE_REMOVED, .most = MAIL_REPLIES_SWEEP_MAX, .entry = &mail_message_removed_entry},
    {.kind = MAIL_REPLY_REJECTED, .most = 1, .entry = &mail_reply_rejected_entry},
};

static const ev_emit replies_withdraw_emits[] = {
    {.kind = MAIL_REPLY_WITHDRAWN, .most = 1, .entry = &mail_reply_withdrawn_entry},
    {.kind = MAIL_MESSAGE_REMOVED, .most = 1, .entry = &mail_message_removed_entry},
    {.kind = MAIL_REPLY_REJECTED, .most = 1, .entry = &mail_reply_rejected_entry},
};

static const ev_emit replies_resolve_unknown_emits[] = {
    {.kind = MAIL_REPLY_RESOLVED, .most = 1, .entry = &mail_reply_resolved_entry},
    {.kind = MAIL_MARK_ANSWERED, .most = MAIL_REPLIES_MARK_BATCH, .entry = &mail_mark_answered_entry},
    {.kind = MAIL_REPLY_REJECTED, .most = 1, .entry = &mail_reply_rejected_entry},
};

static const ev_emit replies_set_window_emits[] = {
    {.kind = MAIL_ANSWER_WINDOW_SET, .most = 1, .entry = &mail_answer_window_set_entry},
    {.kind = MAIL_REPLY_REJECTED, .most = 1, .entry = &mail_reply_rejected_entry},
};

static const ev_emit replies_reply_sent_emits[] = {
    {.kind = MAIL_MARK_ANSWERED, .most = MAIL_REPLIES_MARK_BATCH, .entry = &mail_mark_answered_entry},
    {.kind = MAIL_REPLY_REJECTED, .most = 1, .entry = &mail_reply_rejected_entry},
};

static const ev_emit replies_tick_emits[] = {
    {.kind = MAIL_MESSAGE_REMOVED, .most = MAIL_REPLIES_SWEEP_MAX, .entry = &mail_message_removed_entry},
};

static const ev_handler replies_handlers[] = {
    {.kind = MAIL_REPLY_DRAFT, .least = sizeof(mail_reply_draft), .entry = &mail_reply_draft_entry,
     .handle = replies_thunk_draft, .emits = replies_draft_emits, .emit_count = 2},
    {.kind = MAIL_REPLY_EDIT, .least = sizeof(mail_reply_edit), .entry = &mail_reply_edit_entry,
     .handle = replies_thunk_edit, .emits = replies_edit_emits, .emit_count = 2},
    {.kind = MAIL_REPLY_REWRITE, .least = sizeof(mail_reply_rewrite), .entry = &mail_reply_rewrite_entry,
     .handle = replies_thunk_rewrite, .emits = replies_rewrite_emits, .emit_count = 2},
    {.kind = MAIL_REPLY_APPROVE, .least = sizeof(mail_reply_approve), .entry = &mail_reply_approve_entry,
     .handle = replies_thunk_approve, .emits = replies_approve_emits, .emit_count = 4},
    {.kind = MAIL_REPLY_WITHDRAW, .least = sizeof(mail_reply_withdraw), .entry = &mail_reply_withdraw_entry,
     .handle = replies_thunk_withdraw, .emits = replies_withdraw_emits, .emit_count = 3},
    {.kind = MAIL_REPLY_RESOLVE_UNKNOWN, .least = sizeof(mail_reply_resolve_unknown),
     .entry = &mail_reply_resolve_unknown_entry, .handle = replies_thunk_resolve_unknown,
     .emits = replies_resolve_unknown_emits, .emit_count = 3},
    {.kind = MAIL_SET_ANSWER_WINDOW, .least = sizeof(mail_answer_window_set),
     .entry = &mail_set_answer_window_entry, .handle = replies_thunk_set_window,
     .emits = replies_set_window_emits, .emit_count = 2},
    {.kind = MAIL_REPLY_SENT, .least = sizeof(mail_reply_sent), .entry = &mail_reply_sent_entry,
     .handle = replies_thunk_reply_sent, .emits = replies_reply_sent_emits, .emit_count = 2},
    {.kind = MAIL_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = replies_thunk_tick, .emits = replies_tick_emits, .emit_count = 1},
};

static const ev_fold replies_book_folds[] = {
    {.kind = MAIL_THREAD_OPENED, .least = sizeof(mail_thread_opened), .entry = &mail_thread_opened_entry,
     .fold = replies_book_thunk_thread_opened},
    {.kind = MAIL_MESSAGE_RECEIVED, .least = sizeof(mail_message_received), .entry = &mail_message_received_entry,
     .fold = replies_book_thunk_message_received},
    {.kind = MAIL_MESSAGE_ANSWERED, .least = sizeof(mail_state_changed), .entry = &mail_message_answered_entry,
     .fold = replies_book_thunk_message_answered},
    {.kind = MAIL_MESSAGE_DROPPED, .least = sizeof(mail_state_changed), .entry = &mail_message_dropped_entry,
     .fold = replies_book_thunk_message_dropped},
    {.kind = MAIL_MESSAGE_REMOVED, .least = sizeof(mail_message_removed), .entry = &mail_message_removed_entry,
     .fold = replies_book_thunk_message_removed},
    {.kind = MAIL_REPLY_DRAFTED, .least = sizeof(mail_reply_drafted), .entry = &mail_reply_drafted_entry,
     .fold = replies_book_thunk_reply_drafted},
    {.kind = MAIL_REPLY_EDITED, .least = sizeof(mail_reply_revised), .entry = &mail_reply_edited_entry,
     .fold = replies_book_thunk_reply_edited},
    {.kind = MAIL_REPLY_REWRITTEN, .least = sizeof(mail_reply_revised), .entry = &mail_reply_rewritten_entry,
     .fold = replies_book_thunk_reply_rewritten},
    {.kind = MAIL_REPLY_APPROVED, .least = sizeof(mail_reply_approved), .entry = &mail_reply_approved_entry,
     .fold = replies_book_thunk_reply_approved},
    {.kind = MAIL_REPLY_READY, .least = sizeof(mail_reply_ready), .entry = &mail_reply_ready_entry,
     .fold = replies_book_thunk_reply_ready},
    {.kind = MAIL_REPLY_UNSUPPORTED, .least = sizeof(mail_reply_unsupported),
     .entry = &mail_reply_unsupported_entry, .fold = replies_book_thunk_reply_unsupported},
    {.kind = MAIL_REPLY_SENT, .least = sizeof(mail_reply_sent), .entry = &mail_reply_sent_entry,
     .fold = replies_book_thunk_reply_sent},
    {.kind = MAIL_REPLY_FAILED, .least = sizeof(mail_reply_failed), .entry = &mail_reply_failed_entry,
     .fold = replies_book_thunk_reply_failed},
    {.kind = MAIL_REPLY_FAILED_TOO_LONG, .least = sizeof(mail_reply_failed),
     .entry = &mail_reply_failed_too_long_entry, .fold = replies_book_thunk_reply_failed},
    {.kind = MAIL_REPLY_FAILED_WINDOW_CLOSED, .least = sizeof(mail_reply_failed),
     .entry = &mail_reply_failed_window_closed_entry, .fold = replies_book_thunk_reply_failed},
    {.kind = MAIL_REPLY_UNKNOWN, .least = sizeof(mail_reply_unknown), .entry = &mail_reply_unknown_entry,
     .fold = replies_book_thunk_reply_unknown},
    {.kind = MAIL_REPLY_RESOLVED, .least = sizeof(mail_reply_resolved), .entry = &mail_reply_resolved_entry,
     .fold = replies_book_thunk_reply_resolved},
    {.kind = MAIL_REPLY_WITHDRAWN, .least = sizeof(mail_reply_withdrawn), .entry = &mail_reply_withdrawn_entry,
     .fold = replies_book_thunk_reply_withdrawn},
    {.kind = MAIL_ANSWER_WINDOW_SET, .least = sizeof(mail_answer_window_set),
     .entry = &mail_answer_window_set_entry, .fold = replies_book_thunk_answer_window_set},
    {.kind = MAIL_REPLY_REJECTED, .least = sizeof(mail_reply_rejected), .entry = &mail_reply_rejected_entry,
     .fold = replies_book_thunk_reply_rejected},
    {.kind = MAIL_RECEIVE_MESSAGE, .least = sizeof(mail_receive_message), .entry = &mail_receive_message_entry,
     .fold = replies_book_thunk_receive_message},
    {.kind = MAIL_RECEIVE_WINDOW, .least = sizeof(mail_receive_window), .entry = &mail_receive_window_entry,
     .fold = replies_book_thunk_receive_window},
    {.kind = MAIL_RETENTION_SET, .least = sizeof(mail_retention_set), .entry = &mail_retention_set_entry,
     .fold = replies_book_thunk_retention_set},
    {.kind = MAIL_THREAD_ERASED, .least = sizeof(mail_thread_erased), .entry = &mail_thread_erased_entry,
     .fold = replies_book_thunk_thread_erased},
};

static const ev_selector replies_selectors[] = {
    {.name = "mail.replies", .offset = offsetof(replies_state, book), .bytes = sizeof(mail_replies_book),
     .folds = replies_book_folds, .fold_count = sizeof replies_book_folds / sizeof replies_book_folds[0]},
};

static const ev_read replies_reads[] = {
    {.selector = "mail.replies", .bytes = sizeof(mail_replies_book)},
};

const ev_module replies_module = {
    .name = "mail.replies",
    .handlers = replies_handlers,
    .handler_count = sizeof replies_handlers / sizeof replies_handlers[0],
    .reads = replies_reads,
    .read_count = sizeof replies_reads / sizeof replies_reads[0],
    .selectors = replies_selectors,
    .selector_count = sizeof replies_selectors / sizeof replies_selectors[0],
    .state_bytes = sizeof(replies_state),
};

const mail_replies_book *replies_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(mail_replies_book));
}

bool replies_emit_mail_reply_drafted(ev_out *out, const mail_reply_drafted *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_DRAFTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool replies_emit_mail_reply_edited(ev_out *out, const mail_reply_revised *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_EDITED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool replies_emit_mail_reply_rewritten(ev_out *out, const mail_reply_revised *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_REWRITTEN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool replies_emit_mail_reply_approved(ev_out *out, const mail_reply_approved *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_APPROVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool replies_emit_mail_reply_ready(ev_out *out, const mail_reply_ready *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_READY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool replies_emit_mail_reply_resolved(ev_out *out, const mail_reply_resolved *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_RESOLVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool replies_emit_mail_reply_withdrawn(ev_out *out, const mail_reply_withdrawn *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_WITHDRAWN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool replies_emit_mail_answer_window_set(ev_out *out, const mail_answer_window_set *event) {
    unsigned char *payload = ev_reserve(out, MAIL_ANSWER_WINDOW_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool replies_emit_mail_reply_rejected(ev_out *out, const mail_reply_rejected *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool replies_emit_mail_mark_answered(ev_out *out, const mail_mark_state *event) {
    unsigned char *payload = ev_reserve(out, MAIL_MARK_ANSWERED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool replies_emit_mail_message_removed(ev_out *out, const mail_message_removed *event) {
    unsigned char *payload = ev_reserve(out, MAIL_MESSAGE_REMOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
