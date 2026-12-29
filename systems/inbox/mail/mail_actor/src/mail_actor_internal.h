#ifndef SYSTEMS_INBOX_MAIL_MAIL_ACTOR_SRC_MAIL_ACTOR_INTERNAL_H
#define SYSTEMS_INBOX_MAIL_MAIL_ACTOR_SRC_MAIL_ACTOR_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/inbox/mail/inbox_view/inbox_view.h"
#include "systems/inbox/mail/mail_actor/mail_actor.h"
#include "systems/inbox/mail/messages/messages.h"
#include "systems/inbox/mail/replies/replies.h"

static const uint32_t MAIL_ACTOR_NO_SLOT = 0xFFFFFFFFU;

enum { MAIL_ACTOR_TIME_US_PER_S = 1000000 };

__attribute__((warn_unused_result)) bool mail_actor_all_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) bool mail_actor_valid_channel(uint8_t channel);
__attribute__((warn_unused_result)) int64_t mail_actor_time_seconds(int64_t time_us);
void mail_actor_bump(uint32_t *counter);
void mail_actor_recount(mail_actor_book *book);
__attribute__((warn_unused_result)) uint32_t mail_actor_recipient_slot(const mail_actor_book *book, const uint8_t thread_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t mail_actor_flight_slot(const mail_actor_book *book, const uint8_t reply_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t mail_actor_free_recipient(const mail_actor_book *book);
__attribute__((warn_unused_result)) uint32_t mail_actor_free_flight(const mail_actor_book *book);
__attribute__((warn_unused_result)) bool mail_actor_thread_live(const mail_messages_book *messages, const uint8_t thread_id[MAIL_ID_BYTES]);

void mail_actor_on_reply_ready(const ev_view *view, const ev_head *head,
                               const mail_reply_ready *event, ev_out *out);
void mail_actor_on_send_ended(const ev_view *view, const ev_head *head,
                              const mail_send_ended *event, ev_out *out);
void mail_actor_on_reply_withdrawn(const ev_view *view, const ev_head *head,
                                   const mail_reply_withdrawn *event, ev_out *out);
void mail_actor_on_reply_edited(const ev_view *view, const ev_head *head,
                                const mail_reply_revised *event, ev_out *out);
void mail_actor_on_reply_rewritten(const ev_view *view, const ev_head *head,
                                   const mail_reply_revised *event, ev_out *out);
void mail_actor_on_thread_erased(const ev_view *view, const ev_head *head,
                                 const mail_thread_erased *event, ev_out *out);
void mail_actor_on_started(const ev_view *view, const ev_head *head,
                           const ev_started *event, ev_out *out);

void mail_actor_book_on_recipient_blob(void *state, const ev_head *head, const mail_recipient_blob *event);
void mail_actor_book_on_send_wanted(void *state, const ev_head *head, const mail_send_wanted *event);
void mail_actor_book_on_send_wanted_page(void *state, const ev_head *head,
                                         const mail_send_wanted_page *event);
void mail_actor_book_on_send_ended(void *state, const ev_head *head, const mail_send_ended *event);
void mail_actor_book_on_send_cancel(void *state, const ev_head *head, const mail_send_cancel *event);
void mail_actor_book_on_reply_sent(void *state, const ev_head *head, const mail_reply_sent *event);
void mail_actor_book_on_reply_failed(void *state, const ev_head *head, const mail_reply_failed *event);
void mail_actor_book_on_reply_unknown(void *state, const ev_head *head, const mail_reply_unknown *event);
void mail_actor_book_on_reply_resolved(void *state, const ev_head *head, const mail_reply_resolved *event);
void mail_actor_book_on_reply_withdrawn(void *state, const ev_head *head, const mail_reply_withdrawn *event);
void mail_actor_book_on_send_refused(void *state, const ev_head *head, const mail_send_refused *event);
void mail_actor_book_on_reply_unsupported(void *state, const ev_head *head,
                                          const mail_reply_unsupported *event);
void mail_actor_book_on_thread_erased(void *state, const ev_head *head, const mail_thread_erased *event);

__attribute__((warn_unused_result)) const mail_actor_book *mail_actor_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const mail_messages_book *mail_actor_read_messages(const ev_view *view);
__attribute__((warn_unused_result)) const mail_replies_book *mail_actor_read_replies(const ev_view *view);
__attribute__((warn_unused_result)) const inbox_view_access_book *mail_actor_read_access(const ev_view *view);

__attribute__((warn_unused_result)) bool mail_actor_emit_send_wanted(ev_out *out, const mail_send_wanted *event);
__attribute__((warn_unused_result)) bool mail_actor_emit_send_wanted_long(ev_out *out, const mail_send_wanted *event);
__attribute__((warn_unused_result)) bool mail_actor_emit_send_wanted_page(ev_out *out, const mail_send_wanted_page *event);
__attribute__((warn_unused_result)) bool mail_actor_emit_send_refused(ev_out *out, const mail_send_refused *event);
__attribute__((warn_unused_result)) bool mail_actor_emit_send_cancel(ev_out *out, const mail_send_cancel *event);
__attribute__((warn_unused_result)) bool mail_actor_emit_reply_unsupported(ev_out *out, const mail_reply_unsupported *event);
__attribute__((warn_unused_result)) bool mail_actor_emit_reply_sent(ev_out *out, const mail_reply_sent *event);
__attribute__((warn_unused_result)) bool mail_actor_emit_reply_failed(ev_out *out, const mail_reply_failed *event);
__attribute__((warn_unused_result)) bool mail_actor_emit_reply_failed_too_long(ev_out *out, const mail_reply_failed *event);
__attribute__((warn_unused_result)) bool mail_actor_emit_reply_failed_window_closed(ev_out *out, const mail_reply_failed *event);
__attribute__((warn_unused_result)) bool mail_actor_emit_reply_unknown(ev_out *out, const mail_reply_unknown *event);

#endif
