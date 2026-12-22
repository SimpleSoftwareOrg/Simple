#include "systems/inbox/mail/waiting_summary/src/waiting_summary_internal.h"

static bool waiting_summary_emit_tick(ev_out *out, const mail_waiting_summary *summary) {
    mail_waiting_for_posting posting;
    if (out == NULL || summary == NULL) return false;
    posting = (mail_waiting_for_posting){.oldest_received_utc = summary->oldest_received_utc,
                                         .waiting_count = summary->waiting_count,
                                         .replies_pending_count = summary->replies_pending_count};
    if (!waiting_summary_emit_mail_waiting_summary(out, summary)) return false;
    return waiting_summary_emit_for_posting(out, &posting);
}

void waiting_summary_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const waiting_summary_book *book = waiting_summary_read_book(view);
    const mail_messages_book *messages = waiting_summary_read_messages(view);
    const mail_replies_book *replies = waiting_summary_read_replies(view);
    waiting_summary_scratch *scratch;
    mail_waiting_summary summary;
    uint32_t scratch_bytes = 0;
    (void)head;
    if (book == NULL || messages == NULL || replies == NULL || event == NULL || out == NULL) return;
    scratch = ev_scratch(out, &scratch_bytes);
    if (scratch == NULL || scratch_bytes < WAITING_SUMMARY_SCRATCH_BYTES) return;
    summary = waiting_summary_effective(messages, replies, (int64_t)event->at_s, scratch);
    if (book->emitted_once != 0U && waiting_summary_same(&book->emitted, &summary)) return;
    (void)waiting_summary_emit_tick(out, &summary);
}
