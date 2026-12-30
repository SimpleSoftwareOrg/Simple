#ifndef SYSTEMS_INBOX_MAIL_WAITING_SUMMARY_SRC_WAITING_SUMMARY_INTERNAL_H
#define SYSTEMS_INBOX_MAIL_WAITING_SUMMARY_SRC_WAITING_SUMMARY_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/inbox/mail/waiting_summary/waiting_summary.h"

typedef struct waiting_summary_scratch {
    mail_removal_item message_removals[MAIL_SWEEP_MAX];
    mail_reply_removal_item reply_removals[MAIL_REPLIES_SWEEP_MAX];
} waiting_summary_scratch;

_Static_assert(sizeof(waiting_summary_scratch) == WAITING_SUMMARY_SCRATCH_BYTES,
               "waiting_summary_scratch is 4096 bytes");

__attribute__((warn_unused_result)) const waiting_summary_book *waiting_summary_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const mail_messages_book *waiting_summary_read_messages(const ev_view *view);
__attribute__((warn_unused_result)) const mail_replies_book *waiting_summary_read_replies(const ev_view *view);
__attribute__((warn_unused_result)) mail_waiting_summary waiting_summary_effective(const mail_messages_book *messages,
                                                                                   const mail_replies_book *replies, int64_t now_utc,
                                                                                   waiting_summary_scratch *scratch);
void waiting_summary_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void waiting_summary_book_on_summary(void *state, const ev_head *head, const mail_waiting_summary *event);
void waiting_summary_book_on_started(void *state, const ev_head *head, const ev_started *event);
__attribute__((warn_unused_result)) bool waiting_summary_emit_mail_waiting_summary(ev_out *out, const mail_waiting_summary *event);
__attribute__((warn_unused_result)) bool waiting_summary_emit_for_posting(ev_out *out, const mail_waiting_for_posting *event);

#endif
