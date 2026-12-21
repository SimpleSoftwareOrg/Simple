#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/mail/mail_actor/src/mail_actor_internal.h"

static void mail_actor_thunk_reply_ready(const ev_view *view, const ev_head *head,
                                         const unsigned char *payload, ev_out *out) {
    mail_reply_ready event;
    memcpy(&event, payload, sizeof event);
    mail_actor_on_reply_ready(view, head, &event, out);
}

static void mail_actor_thunk_send_ended(const ev_view *view, const ev_head *head,
                                        const unsigned char *payload, ev_out *out) {
    mail_send_ended event;
    memcpy(&event, payload, sizeof event);
    mail_actor_on_send_ended(view, head, &event, out);
}

static void mail_actor_thunk_reply_withdrawn(const ev_view *view, const ev_head *head,
                                             const unsigned char *payload, ev_out *out) {
    mail_reply_withdrawn event;
    memcpy(&event, payload, sizeof event);
    mail_actor_on_reply_withdrawn(view, head, &event, out);
}

static void mail_actor_thunk_reply_edited(const ev_view *view, const ev_head *head,
                                          const unsigned char *payload, ev_out *out) {
    mail_reply_revised event;
    memcpy(&event, payload, sizeof event);
    mail_actor_on_reply_edited(view, head, &event, out);
}

static void mail_actor_thunk_reply_rewritten(const ev_view *view, const ev_head *head,
                                             const unsigned char *payload, ev_out *out) {
    mail_reply_revised event;
    memcpy(&event, payload, sizeof event);
    mail_actor_on_reply_rewritten(view, head, &event, out);
}

static void mail_actor_thunk_thread_erased(const ev_view *view, const ev_head *head,
                                           const unsigned char *payload, ev_out *out) {
    mail_thread_erased event;
    memcpy(&event, payload, sizeof event);
    mail_actor_on_thread_erased(view, head, &event, out);
}

static void mail_actor_thunk_started(const ev_view *view, const ev_head *head,
                                     const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    mail_actor_on_started(view, head, &event, out);
}

static void mail_actor_book_thunk_recipient_blob(void *state, const ev_head *head, const unsigned char *payload) {
    mail_recipient_blob event;
    memcpy(&event, payload, sizeof event);
    mail_actor_book_on_recipient_blob(state, head, &event);
}

static void mail_actor_book_thunk_send_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    mail_send_wanted event;
    memcpy(&event, payload, sizeof event);
    mail_actor_book_on_send_wanted(state, head, &event);
}

static void mail_actor_book_thunk_send_wanted_page(void *state, const ev_head *head,
                                                   const unsigned char *payload) {
    mail_send_wanted_page event;
    memcpy(&event, payload, sizeof event);
    mail_actor_book_on_send_wanted_page(state, head, &event);
}

static void mail_actor_book_thunk_send_ended(void *state, const ev_head *head, const unsigned char *payload) {
    mail_send_ended event;
    memcpy(&event, payload, sizeof event);
    mail_actor_book_on_send_ended(state, head, &event);
}

static void mail_actor_book_thunk_send_cancel(void *state, const ev_head *head, const unsigned char *payload) {
    mail_send_cancel event;
    memcpy(&event, payload, sizeof event);
    mail_actor_book_on_send_cancel(state, head, &event);
}

static void mail_actor_book_thunk_reply_sent(void *state, const ev_head *head, const unsigned char *payload) {
    mail_reply_sent event;
    memcpy(&event, payload, sizeof event);
    mail_actor_book_on_reply_sent(state, head, &event);
}

static void mail_actor_book_thunk_reply_failed(void *state, const ev_head *head, const unsigned char *payload) {
    mail_reply_failed event;
    memcpy(&event, payload, sizeof event);
    mail_actor_book_on_reply_failed(state, head, &event);
}

static void mail_actor_book_thunk_reply_unknown(void *state, const ev_head *head, const unsigned char *payload) {
    mail_reply_unknown event;
    memcpy(&event, payload, sizeof event);
    mail_actor_book_on_reply_unknown(state, head, &event);
}

static void mail_actor_book_thunk_reply_resolved(void *state, const ev_head *head, const unsigned char *payload) {
    mail_reply_resolved event;
    memcpy(&event, payload, sizeof event);
    mail_actor_book_on_reply_resolved(state, head, &event);
}

static void mail_actor_book_thunk_reply_withdrawn(void *state, const ev_head *head, const unsigned char *payload) {
    mail_reply_withdrawn event;
    memcpy(&event, payload, sizeof event);
    mail_actor_book_on_reply_withdrawn(state, head, &event);
}

static void mail_actor_book_thunk_send_refused(void *state, const ev_head *head, const unsigned char *payload) {
    mail_send_refused event;
    memcpy(&event, payload, sizeof event);
    mail_actor_book_on_send_refused(state, head, &event);
}

static void mail_actor_book_thunk_reply_unsupported(void *state, const ev_head *head, const unsigned char *payload) {
    mail_reply_unsupported event;
    memcpy(&event, payload, sizeof event);
    mail_actor_book_on_reply_unsupported(state, head, &event);
}

static void mail_actor_book_thunk_thread_erased(void *state, const ev_head *head, const unsigned char *payload) {
    mail_thread_erased event;
    memcpy(&event, payload, sizeof event);
    mail_actor_book_on_thread_erased(state, head, &event);
}

static const ev_emit mail_actor_ready_emits[] = {
    {.kind = MAIL_SEND_WANTED, .most = 1, .entry = &mail_send_wanted_entry},
    {.kind = MAIL_SEND_WANTED_LONG, .most = 1, .entry = &mail_send_wanted_long_entry},
    {.kind = MAIL_SEND_WANTED_PAGE, .most = 1, .entry = &mail_send_wanted_page_entry},
    {.kind = MAIL_SEND_REFUSED, .most = 1, .entry = &mail_send_refused_entry},
    {.kind = MAIL_REPLY_UNSUPPORTED, .most = 1, .entry = &mail_reply_unsupported_entry},
    {.kind = MAIL_REPLY_FAILED, .most = 1, .entry = &mail_reply_failed_entry},
    {.kind = MAIL_REPLY_FAILED_TOO_LONG, .most = 1, .entry = &mail_reply_failed_too_long_entry},
    {.kind = MAIL_REPLY_FAILED_WINDOW_CLOSED, .most = 1,
     .entry = &mail_reply_failed_window_closed_entry},
};

static const ev_emit mail_actor_ended_emits[] = {
    {.kind = MAIL_REPLY_SENT, .most = 1, .entry = &mail_reply_sent_entry},
    {.kind = MAIL_REPLY_FAILED, .most = 1, .entry = &mail_reply_failed_entry},
    {.kind = MAIL_REPLY_FAILED_TOO_LONG, .most = 1, .entry = &mail_reply_failed_too_long_entry},
    {.kind = MAIL_REPLY_FAILED_WINDOW_CLOSED, .most = 1,
     .entry = &mail_reply_failed_window_closed_entry},
    {.kind = MAIL_REPLY_UNKNOWN, .most = 1, .entry = &mail_reply_unknown_entry},
};

static const ev_emit mail_actor_withdrawn_emits[] = {
    {.kind = MAIL_SEND_CANCEL, .most = 1, .entry = &mail_send_cancel_entry},
};

static const ev_emit mail_actor_edited_emits[] = {
    {.kind = MAIL_SEND_CANCEL, .most = 1, .entry = &mail_send_cancel_entry},
};

static const ev_emit mail_actor_rewritten_emits[] = {
    {.kind = MAIL_SEND_CANCEL, .most = 1, .entry = &mail_send_cancel_entry},
};

static const ev_emit mail_actor_erased_emits[] = {
    {.kind = MAIL_SEND_CANCEL, .most = MAIL_ACTOR_IN_FLIGHT_CAP, .entry = &mail_send_cancel_entry},
};

static const ev_emit mail_actor_started_emits[] = {
    {.kind = MAIL_REPLY_UNKNOWN, .most = MAIL_ACTOR_IN_FLIGHT_CAP, .entry = &mail_reply_unknown_entry},
};

static const ev_handler mail_actor_handlers[] = {
    {.kind = MAIL_REPLY_READY, .least = sizeof(mail_reply_ready), .entry = &mail_reply_ready_entry,
     .handle = mail_actor_thunk_reply_ready, .emits = mail_actor_ready_emits, .emit_count = 8},
    {.kind = MAIL_SEND_ENDED, .least = sizeof(mail_send_ended), .entry = &mail_send_ended_entry,
     .handle = mail_actor_thunk_send_ended, .emits = mail_actor_ended_emits, .emit_count = 5},
    {.kind = MAIL_REPLY_WITHDRAWN, .least = sizeof(mail_reply_withdrawn), .entry = &mail_reply_withdrawn_entry,
     .handle = mail_actor_thunk_reply_withdrawn, .emits = mail_actor_withdrawn_emits, .emit_count = 1},
    {.kind = MAIL_REPLY_EDITED, .least = sizeof(mail_reply_revised), .entry = &mail_reply_edited_entry,
     .handle = mail_actor_thunk_reply_edited, .emits = mail_actor_edited_emits, .emit_count = 1},
    {.kind = MAIL_REPLY_REWRITTEN, .least = sizeof(mail_reply_revised), .entry = &mail_reply_rewritten_entry,
     .handle = mail_actor_thunk_reply_rewritten, .emits = mail_actor_rewritten_emits, .emit_count = 1},
    {.kind = MAIL_THREAD_ERASED, .least = sizeof(mail_thread_erased), .entry = &mail_thread_erased_entry,
     .handle = mail_actor_thunk_thread_erased, .emits = mail_actor_erased_emits, .emit_count = 1},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = mail_actor_thunk_started, .emits = mail_actor_started_emits, .emit_count = 1},
};

static const ev_fold mail_actor_book_folds[] = {
    {.kind = MAIL_RECIPIENT_BLOB, .least = sizeof(mail_recipient_blob), .entry = &mail_recipient_blob_entry,
     .fold = mail_actor_book_thunk_recipient_blob},
    {.kind = MAIL_RECIPIENT_BLOB_LONG, .least = sizeof(mail_recipient_blob),
     .entry = &mail_recipient_blob_long_entry, .fold = mail_actor_book_thunk_recipient_blob},
    {.kind = MAIL_SEND_WANTED, .least = sizeof(mail_send_wanted), .entry = &mail_send_wanted_entry,
     .fold = mail_actor_book_thunk_send_wanted},
    {.kind = MAIL_SEND_WANTED_LONG, .least = sizeof(mail_send_wanted), .entry = &mail_send_wanted_long_entry,
     .fold = mail_actor_book_thunk_send_wanted},
    {.kind = MAIL_SEND_WANTED_PAGE, .least = sizeof(mail_send_wanted_page),
     .entry = &mail_send_wanted_page_entry, .fold = mail_actor_book_thunk_send_wanted_page},
    {.kind = MAIL_SEND_ENDED, .least = sizeof(mail_send_ended), .entry = &mail_send_ended_entry,
     .fold = mail_actor_book_thunk_send_ended},
    {.kind = MAIL_SEND_CANCEL, .least = sizeof(mail_send_cancel), .entry = &mail_send_cancel_entry,
     .fold = mail_actor_book_thunk_send_cancel},
    {.kind = MAIL_REPLY_SENT, .least = sizeof(mail_reply_sent), .entry = &mail_reply_sent_entry,
     .fold = mail_actor_book_thunk_reply_sent},
    {.kind = MAIL_REPLY_FAILED, .least = sizeof(mail_reply_failed), .entry = &mail_reply_failed_entry,
     .fold = mail_actor_book_thunk_reply_failed},
    {.kind = MAIL_REPLY_FAILED_TOO_LONG, .least = sizeof(mail_reply_failed),
     .entry = &mail_reply_failed_too_long_entry, .fold = mail_actor_book_thunk_reply_failed},
    {.kind = MAIL_REPLY_FAILED_WINDOW_CLOSED, .least = sizeof(mail_reply_failed),
     .entry = &mail_reply_failed_window_closed_entry, .fold = mail_actor_book_thunk_reply_failed},
    {.kind = MAIL_REPLY_UNKNOWN, .least = sizeof(mail_reply_unknown), .entry = &mail_reply_unknown_entry,
     .fold = mail_actor_book_thunk_reply_unknown},
    {.kind = MAIL_REPLY_RESOLVED, .least = sizeof(mail_reply_resolved), .entry = &mail_reply_resolved_entry,
     .fold = mail_actor_book_thunk_reply_resolved},
    {.kind = MAIL_REPLY_WITHDRAWN, .least = sizeof(mail_reply_withdrawn), .entry = &mail_reply_withdrawn_entry,
     .fold = mail_actor_book_thunk_reply_withdrawn},
    {.kind = MAIL_SEND_REFUSED, .least = sizeof(mail_send_refused), .entry = &mail_send_refused_entry,
     .fold = mail_actor_book_thunk_send_refused},
    {.kind = MAIL_REPLY_UNSUPPORTED, .least = sizeof(mail_reply_unsupported),
     .entry = &mail_reply_unsupported_entry, .fold = mail_actor_book_thunk_reply_unsupported},
    {.kind = MAIL_THREAD_ERASED, .least = sizeof(mail_thread_erased), .entry = &mail_thread_erased_entry,
     .fold = mail_actor_book_thunk_thread_erased},
};

static const ev_selector mail_actor_selectors[] = {
    {.name = "mail.actor", .offset = offsetof(mail_actor_state, book), .bytes = sizeof(mail_actor_book),
     .folds = mail_actor_book_folds, .fold_count = sizeof mail_actor_book_folds / sizeof mail_actor_book_folds[0]},
};

static const ev_read mail_actor_reads[] = {
    {.selector = "mail.actor", .bytes = sizeof(mail_actor_book)},
    {.selector = "mail.messages", .bytes = sizeof(mail_messages_book)},
    {.selector = "mail.replies", .bytes = sizeof(mail_replies_book)},
    {.selector = "mail.inbox_access", .bytes = sizeof(inbox_view_access_book)},
};

const ev_module mail_actor_module = {
    .name = "mail.actor",
    .handlers = mail_actor_handlers,
    .handler_count = sizeof mail_actor_handlers / sizeof mail_actor_handlers[0],
    .reads = mail_actor_reads,
    .read_count = sizeof mail_actor_reads / sizeof mail_actor_reads[0],
    .selectors = mail_actor_selectors,
    .selector_count = sizeof mail_actor_selectors / sizeof mail_actor_selectors[0],
    .state_bytes = sizeof(mail_actor_state),
};

const mail_actor_book *mail_actor_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(mail_actor_book));
}

const mail_messages_book *mail_actor_read_messages(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(mail_messages_book));
}

const mail_replies_book *mail_actor_read_replies(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(mail_replies_book));
}

const inbox_view_access_book *mail_actor_read_access(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(inbox_view_access_book));
}

bool mail_actor_emit_send_wanted(ev_out *out, const mail_send_wanted *event) {
    unsigned char *payload = ev_reserve(out, MAIL_SEND_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_actor_emit_send_wanted_long(ev_out *out, const mail_send_wanted *event) {
    unsigned char *payload = ev_reserve(out, MAIL_SEND_WANTED_LONG, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_actor_emit_send_refused(ev_out *out, const mail_send_refused *event) {
    unsigned char *payload = ev_reserve(out, MAIL_SEND_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_actor_emit_send_cancel(ev_out *out, const mail_send_cancel *event) {
    unsigned char *payload = ev_reserve(out, MAIL_SEND_CANCEL, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_actor_emit_reply_unsupported(ev_out *out, const mail_reply_unsupported *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_UNSUPPORTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_actor_emit_reply_sent(ev_out *out, const mail_reply_sent *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_SENT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_actor_emit_reply_failed(ev_out *out, const mail_reply_failed *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_FAILED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_actor_emit_reply_failed_too_long(ev_out *out, const mail_reply_failed *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_FAILED_TOO_LONG, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_actor_emit_reply_unknown(ev_out *out, const mail_reply_unknown *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_UNKNOWN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_actor_emit_send_wanted_page(ev_out *out, const mail_send_wanted_page *event) {
    unsigned char *payload = ev_reserve(out, MAIL_SEND_WANTED_PAGE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool mail_actor_emit_reply_failed_window_closed(ev_out *out, const mail_reply_failed *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REPLY_FAILED_WINDOW_CLOSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
