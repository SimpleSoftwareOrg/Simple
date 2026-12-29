#ifndef SYSTEMS_INBOX_MAIL_MESSAGES_SRC_MESSAGES_INTERNAL_H
#define SYSTEMS_INBOX_MAIL_MESSAGES_SRC_MESSAGES_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/mail/messages/messages.h"

static const uint32_t MAIL_NO_SLOT = 0xFFFFFFFFU;

__attribute__((warn_unused_result)) const mail_messages_book *messages_read_book(const ev_view *view);

__attribute__((warn_unused_result)) bool messages_emit_mail_thread_opened(ev_out *out, const mail_thread_opened *event);
__attribute__((warn_unused_result)) bool messages_emit_mail_message_received(ev_out *out, const mail_message_received *event);
__attribute__((warn_unused_result)) bool messages_emit_mail_message_seen(ev_out *out, const mail_state_changed *event);
__attribute__((warn_unused_result)) bool messages_emit_mail_message_answered(ev_out *out, const mail_state_changed *event);
__attribute__((warn_unused_result)) bool messages_emit_mail_message_dropped(ev_out *out, const mail_state_changed *event);
__attribute__((warn_unused_result)) bool messages_emit_mail_message_removed(ev_out *out, const mail_message_removed *event);
__attribute__((warn_unused_result)) bool messages_emit_mail_retention_set(ev_out *out, const mail_retention_set *event);
__attribute__((warn_unused_result)) bool messages_emit_mail_rejected(ev_out *out, const mail_rejected *event);

__attribute__((warn_unused_result)) bool mail_all_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) bool mail_valid_channel(uint8_t channel);
__attribute__((warn_unused_result)) bool mail_valid_retention(uint16_t days);
__attribute__((warn_unused_result)) int64_t mail_time_seconds(int64_t time_us);
__attribute__((warn_unused_result)) uint16_t mail_open_days(const mail_messages_book *book, uint8_t channel);
__attribute__((warn_unused_result)) uint16_t mail_closed_days(const mail_messages_book *book, uint8_t channel);
__attribute__((warn_unused_result)) bool mail_message_older(const mail_message_slot *left, const mail_message_slot *right);
__attribute__((warn_unused_result)) bool mail_removal_older(const mail_removal_item *left, const mail_removal_item *right);
__attribute__((warn_unused_result)) bool mail_next_removal_after(const mail_messages_book *book, int64_t now_utc,
                                                                 const mail_removal_item *after, mail_removal_item *out_item);

__attribute__((warn_unused_result)) uint32_t mail_find_message_slot(const mail_messages_book *book, const uint8_t message_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t mail_find_free_message(const mail_messages_book *book);
__attribute__((warn_unused_result)) uint32_t mail_find_evict_message(const mail_messages_book *book);
__attribute__((warn_unused_result)) uint32_t mail_find_thread_slot(const mail_messages_book *book, const uint8_t thread_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t mail_find_free_thread(const mail_messages_book *book);
__attribute__((warn_unused_result)) uint32_t mail_find_evict_thread(const mail_messages_book *book);

void messages_on_receive(const ev_view *view, const ev_head *head, const mail_receive_message *event, ev_out *out);
void messages_on_mark_seen(const ev_view *view, const ev_head *head, const mail_mark_state *event, ev_out *out);
void messages_on_mark_answered(const ev_view *view, const ev_head *head, const mail_mark_state *event, ev_out *out);
void messages_on_mark_dropped(const ev_view *view, const ev_head *head, const mail_mark_state *event, ev_out *out);
void messages_on_set_retention(const ev_view *view, const ev_head *head, const mail_retention_set *event, ev_out *out);
void messages_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);

void messages_book_on_thread_opened(void *state, const ev_head *head, const mail_thread_opened *event);
void messages_book_on_message_received(void *state, const ev_head *head, const mail_message_received *event);
void messages_book_on_message_seen(void *state, const ev_head *head, const mail_state_changed *event);
void messages_book_on_message_answered(void *state, const ev_head *head, const mail_state_changed *event);
void messages_book_on_message_dropped(void *state, const ev_head *head, const mail_state_changed *event);
void messages_book_on_message_removed(void *state, const ev_head *head, const mail_message_removed *event);
void messages_book_on_retention_set(void *state, const ev_head *head, const mail_retention_set *event);
void messages_book_on_rejected(void *state, const ev_head *head, const mail_rejected *event);
void messages_book_on_receive_message(void *state, const ev_head *head, const mail_receive_message *event);
void messages_book_on_receive_window(void *state, const ev_head *head, const mail_receive_window *event);
void messages_book_on_thread_linked(void *state, const ev_head *head, const mail_thread_linked *event);
void messages_book_on_thread_unlinked(void *state, const ev_head *head, const mail_thread_unlinked *event);
void messages_book_on_thread_erased(void *state, const ev_head *head, const mail_thread_erased *event);
void messages_book_on_people_removed(void *state, const ev_head *head, const people_removed *event);

#endif
