#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/inbox/mail/messages/src/messages_internal.h"

static void messages_thunk_receive(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    mail_receive_message event;
    memcpy(&event, payload, sizeof event);
    messages_on_receive(view, head, &event, out);
}

static void messages_thunk_mark_seen(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    mail_mark_state event;
    memcpy(&event, payload, sizeof event);
    messages_on_mark_seen(view, head, &event, out);
}

static void messages_thunk_mark_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    mail_mark_state event;
    memcpy(&event, payload, sizeof event);
    messages_on_mark_answered(view, head, &event, out);
}

static void messages_thunk_mark_dropped(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    mail_mark_state event;
    memcpy(&event, payload, sizeof event);
    messages_on_mark_dropped(view, head, &event, out);
}

static void messages_thunk_set_retention(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    mail_retention_set event;
    memcpy(&event, payload, sizeof event);
    messages_on_set_retention(view, head, &event, out);
}

static void messages_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    messages_on_tick(view, head, &event, out);
}

static void messages_book_thunk_thread_opened(void *state, const ev_head *head, const unsigned char *payload) {
    mail_thread_opened event;
    memcpy(&event, payload, sizeof event);
    messages_book_on_thread_opened(state, head, &event);
}

static void messages_book_thunk_message_received(void *state, const ev_head *head, const unsigned char *payload) {
    mail_message_received event;
    memcpy(&event, payload, sizeof event);
    messages_book_on_message_received(state, head, &event);
}

static void messages_book_thunk_message_seen(void *state, const ev_head *head, const unsigned char *payload) {
    mail_state_changed event;
    memcpy(&event, payload, sizeof event);
    messages_book_on_message_seen(state, head, &event);
}

static void messages_book_thunk_message_answered(void *state, const ev_head *head, const unsigned char *payload) {
    mail_state_changed event;
    memcpy(&event, payload, sizeof event);
    messages_book_on_message_answered(state, head, &event);
}

static void messages_book_thunk_message_dropped(void *state, const ev_head *head, const unsigned char *payload) {
    mail_state_changed event;
    memcpy(&event, payload, sizeof event);
    messages_book_on_message_dropped(state, head, &event);
}

static void messages_book_thunk_message_removed(void *state, const ev_head *head, const unsigned char *payload) {
    mail_message_removed event;
    memcpy(&event, payload, sizeof event);
    messages_book_on_message_removed(state, head, &event);
}

static void messages_book_thunk_retention_set(void *state, const ev_head *head, const unsigned char *payload) {
    mail_retention_set event;
    memcpy(&event, payload, sizeof event);
    messages_book_on_retention_set(state, head, &event);
}

static void messages_book_thunk_rejected(void *state, const ev_head *head, const unsigned char *payload) {
    mail_rejected event;
    memcpy(&event, payload, sizeof event);
    messages_book_on_rejected(state, head, &event);
}

static void messages_book_thunk_receive_message(void *state, const ev_head *head, const unsigned char *payload) {
    mail_receive_message event;
    memcpy(&event, payload, sizeof event);
    messages_book_on_receive_message(state, head, &event);
}

static void messages_book_thunk_receive_window(void *state, const ev_head *head, const unsigned char *payload) {
    mail_receive_window event;
    memcpy(&event, payload, sizeof event);
    messages_book_on_receive_window(state, head, &event);
}

static void messages_book_thunk_thread_linked(void *state, const ev_head *head, const unsigned char *payload) {
    mail_thread_linked event;
    memcpy(&event, payload, sizeof event);
    messages_book_on_thread_linked(state, head, &event);
}

static void messages_book_thunk_thread_unlinked(void *state, const ev_head *head, const unsigned char *payload) {
    mail_thread_unlinked event;
    memcpy(&event, payload, sizeof event);
    messages_book_on_thread_unlinked(state, head, &event);
}

static void messages_book_thunk_thread_erased(void *state, const ev_head *head, const unsigned char *payload) {
    mail_thread_erased event;
    memcpy(&event, payload, sizeof event);
    messages_book_on_thread_erased(state, head, &event);
}

static void messages_book_thunk_people_removed(void *state, const ev_head *head, const unsigned char *payload) {
    people_removed event;
    memcpy(&event, payload, sizeof event);
    messages_book_on_people_removed(state, head, &event);
}

static const ev_emit messages_receive_emits[] = {
    {.kind = MAIL_THREAD_OPENED, .most = 1, .entry = &mail_thread_opened_entry},
    {.kind = MAIL_MESSAGE_RECEIVED, .most = 1, .entry = &mail_message_received_entry},
    {.kind = MAIL_REJECTED, .most = 1, .entry = &mail_rejected_entry},
};

static const ev_emit messages_mark_seen_emits[] = {
    {.kind = MAIL_MESSAGE_SEEN, .most = 1, .entry = &mail_message_seen_entry},
    {.kind = MAIL_REJECTED, .most = 1, .entry = &mail_rejected_entry},
};

static const ev_emit messages_mark_answered_emits[] = {
    {.kind = MAIL_MESSAGE_ANSWERED, .most = 1, .entry = &mail_message_answered_entry},
    {.kind = MAIL_REJECTED, .most = 1, .entry = &mail_rejected_entry},
};

static const ev_emit messages_mark_dropped_emits[] = {
    {.kind = MAIL_MESSAGE_DROPPED, .most = 1, .entry = &mail_message_dropped_entry},
    {.kind = MAIL_REJECTED, .most = 1, .entry = &mail_rejected_entry},
};

static const ev_emit messages_set_retention_emits[] = {
    {.kind = MAIL_RETENTION_SET, .most = 1, .entry = &mail_retention_set_entry},
    {.kind = MAIL_REJECTED, .most = 1, .entry = &mail_rejected_entry},
};

static const ev_emit messages_tick_emits[] = {
    {.kind = MAIL_MESSAGE_REMOVED, .most = MAIL_SWEEP_MAX, .entry = &mail_message_removed_entry},
};

static const ev_handler messages_handlers[] = {
    {.kind = MAIL_RECEIVE_MESSAGE, .least = sizeof(mail_receive_message), .entry = &mail_receive_message_entry,
     .handle = messages_thunk_receive, .emits = messages_receive_emits, .emit_count = 3},
    {.kind = MAIL_MARK_SEEN, .least = sizeof(mail_mark_state), .entry = &mail_mark_seen_entry,
     .handle = messages_thunk_mark_seen, .emits = messages_mark_seen_emits, .emit_count = 2},
    {.kind = MAIL_MARK_ANSWERED, .least = sizeof(mail_mark_state), .entry = &mail_mark_answered_entry,
     .handle = messages_thunk_mark_answered, .emits = messages_mark_answered_emits, .emit_count = 2},
    {.kind = MAIL_MARK_DROPPED, .least = sizeof(mail_mark_state), .entry = &mail_mark_dropped_entry,
     .handle = messages_thunk_mark_dropped, .emits = messages_mark_dropped_emits, .emit_count = 2},
    {.kind = MAIL_SET_RETENTION, .least = sizeof(mail_retention_set), .entry = &mail_set_retention_entry,
     .handle = messages_thunk_set_retention, .emits = messages_set_retention_emits, .emit_count = 2},
    {.kind = MAIL_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = messages_thunk_tick, .emits = messages_tick_emits, .emit_count = 1},
};

static const ev_fold messages_book_folds[] = {
    {.kind = MAIL_THREAD_OPENED, .least = sizeof(mail_thread_opened), .entry = &mail_thread_opened_entry,
     .fold = messages_book_thunk_thread_opened},
    {.kind = MAIL_MESSAGE_RECEIVED, .least = sizeof(mail_message_received), .entry = &mail_message_received_entry,
     .fold = messages_book_thunk_message_received},
    {.kind = MAIL_MESSAGE_SEEN, .least = sizeof(mail_state_changed), .entry = &mail_message_seen_entry,
     .fold = messages_book_thunk_message_seen},
    {.kind = MAIL_MESSAGE_ANSWERED, .least = sizeof(mail_state_changed), .entry = &mail_message_answered_entry,
     .fold = messages_book_thunk_message_answered},
    {.kind = MAIL_MESSAGE_DROPPED, .least = sizeof(mail_state_changed), .entry = &mail_message_dropped_entry,
     .fold = messages_book_thunk_message_dropped},
    {.kind = MAIL_MESSAGE_REMOVED, .least = sizeof(mail_message_removed), .entry = &mail_message_removed_entry,
     .fold = messages_book_thunk_message_removed},
    {.kind = MAIL_RETENTION_SET, .least = sizeof(mail_retention_set), .entry = &mail_retention_set_entry,
     .fold = messages_book_thunk_retention_set},
    {.kind = MAIL_REJECTED, .least = sizeof(mail_rejected), .entry = &mail_rejected_entry,
     .fold = messages_book_thunk_rejected},
    {.kind = MAIL_RECEIVE_MESSAGE, .least = sizeof(mail_receive_message), .entry = &mail_receive_message_entry,
     .fold = messages_book_thunk_receive_message},
    {.kind = MAIL_RECEIVE_WINDOW, .least = sizeof(mail_receive_window), .entry = &mail_receive_window_entry,
     .fold = messages_book_thunk_receive_window},
    {.kind = MAIL_THREAD_LINKED, .least = sizeof(mail_thread_linked), .entry = &mail_thread_linked_entry,
     .fold = messages_book_thunk_thread_linked},
    {.kind = MAIL_THREAD_UNLINKED, .least = sizeof(mail_thread_unlinked), .entry = &mail_thread_unlinked_entry,
     .fold = messages_book_thunk_thread_unlinked},
    {.kind = MAIL_THREAD_ERASED, .least = sizeof(mail_thread_erased), .entry = &mail_thread_erased_entry,
     .fold = messages_book_thunk_thread_erased},
    {.kind = INBOX_FOREIGN_PEOPLE_REMOVED, .least = sizeof(people_removed), .entry = &people_removed_entry,
     .fold = messages_book_thunk_people_removed},
};

static const ev_selector messages_selectors[] = {
    {.name = "mail.messages", .offset = offsetof(messages_state, book), .bytes = sizeof(mail_messages_book),
     .folds = messages_book_folds, .fold_count = sizeof messages_book_folds / sizeof messages_book_folds[0]},
};

static const ev_read messages_reads[] = {
    {.selector = "mail.messages", .bytes = sizeof(mail_messages_book)},
};

const ev_module messages_module = {
    .name = "mail.messages",
    .handlers = messages_handlers,
    .handler_count = sizeof messages_handlers / sizeof messages_handlers[0],
    .reads = messages_reads,
    .read_count = sizeof messages_reads / sizeof messages_reads[0],
    .selectors = messages_selectors,
    .selector_count = sizeof messages_selectors / sizeof messages_selectors[0],
    .state_bytes = sizeof(messages_state),
};

const mail_messages_book *messages_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(mail_messages_book));
}

bool messages_emit_mail_thread_opened(ev_out *out, const mail_thread_opened *event) {
    unsigned char *payload = ev_reserve(out, MAIL_THREAD_OPENED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool messages_emit_mail_message_received(ev_out *out, const mail_message_received *event) {
    unsigned char *payload = ev_reserve(out, MAIL_MESSAGE_RECEIVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool messages_emit_mail_message_seen(ev_out *out, const mail_state_changed *event) {
    unsigned char *payload = ev_reserve(out, MAIL_MESSAGE_SEEN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool messages_emit_mail_message_answered(ev_out *out, const mail_state_changed *event) {
    unsigned char *payload = ev_reserve(out, MAIL_MESSAGE_ANSWERED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool messages_emit_mail_message_dropped(ev_out *out, const mail_state_changed *event) {
    unsigned char *payload = ev_reserve(out, MAIL_MESSAGE_DROPPED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool messages_emit_mail_message_removed(ev_out *out, const mail_message_removed *event) {
    unsigned char *payload = ev_reserve(out, MAIL_MESSAGE_REMOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool messages_emit_mail_retention_set(ev_out *out, const mail_retention_set *event) {
    unsigned char *payload = ev_reserve(out, MAIL_RETENTION_SET, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool messages_emit_mail_rejected(ev_out *out, const mail_rejected *event) {
    unsigned char *payload = ev_reserve(out, MAIL_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
