#include <stddef.h>
#include <string.h>

#include "systems/inbox/mail/waiting_summary/src/waiting_summary_internal.h"

static void waiting_summary_thunk_tick(const ev_view *view, const ev_head *head,
                                       const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    waiting_summary_on_tick(view, head, &event, out);
}

static void waiting_summary_book_thunk_summary(void *state, const ev_head *head,
                                               const unsigned char *payload) {
    mail_waiting_summary event;
    memcpy(&event, payload, sizeof event);
    waiting_summary_book_on_summary(state, head, &event);
}

static void waiting_summary_book_thunk_started(void *state, const ev_head *head,
                                               const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    waiting_summary_book_on_started(state, head, &event);
}

static const ev_emit waiting_summary_tick_emits[] = {
    {.kind = MAIL_WAITING_SUMMARY, .most = 1, .entry = &mail_waiting_summary_entry},
    {.kind = MAIL_WAITING_FOR_POSTING, .most = 1, .entry = &mail_waiting_for_posting_entry},
};

static const ev_handler waiting_summary_handlers[] = {
    {.kind = MAIL_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = waiting_summary_thunk_tick, .emits = waiting_summary_tick_emits,
     .emit_count = sizeof waiting_summary_tick_emits / sizeof waiting_summary_tick_emits[0]},
};

static const ev_fold waiting_summary_book_folds[] = {
    {.kind = MAIL_WAITING_SUMMARY, .least = sizeof(mail_waiting_summary), .entry = &mail_waiting_summary_entry,
     .fold = waiting_summary_book_thunk_summary},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = waiting_summary_book_thunk_started},
};

static const ev_selector waiting_summary_selectors[] = {
    {.name = "mail.waiting_summary", .offset = offsetof(waiting_summary_state, book),
     .bytes = sizeof(waiting_summary_book), .folds = waiting_summary_book_folds,
     .fold_count = sizeof waiting_summary_book_folds / sizeof waiting_summary_book_folds[0]},
};

static const ev_read waiting_summary_reads[] = {
    {.selector = "mail.waiting_summary", .bytes = sizeof(waiting_summary_book)},
    {.selector = "mail.messages", .bytes = sizeof(mail_messages_book)},
    {.selector = "mail.replies", .bytes = sizeof(mail_replies_book)},
};

const ev_module waiting_summary_module = {
    .name = "mail.waiting_summary",
    .handlers = waiting_summary_handlers,
    .handler_count = sizeof waiting_summary_handlers / sizeof waiting_summary_handlers[0],
    .reads = waiting_summary_reads,
    .read_count = sizeof waiting_summary_reads / sizeof waiting_summary_reads[0],
    .selectors = waiting_summary_selectors,
    .selector_count = sizeof waiting_summary_selectors / sizeof waiting_summary_selectors[0],
    .state_bytes = sizeof(waiting_summary_state),
    .scratch_bytes = WAITING_SUMMARY_SCRATCH_BYTES,
};

const waiting_summary_book *waiting_summary_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(waiting_summary_book));
}

const mail_messages_book *waiting_summary_read_messages(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(mail_messages_book));
}

const mail_replies_book *waiting_summary_read_replies(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(mail_replies_book));
}

bool waiting_summary_emit_mail_waiting_summary(ev_out *out, const mail_waiting_summary *event) {
    unsigned char *payload = ev_reserve(out, MAIL_WAITING_SUMMARY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool waiting_summary_emit_for_posting(ev_out *out, const mail_waiting_for_posting *event) {
    unsigned char *payload = ev_reserve(out, MAIL_WAITING_FOR_POSTING, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
