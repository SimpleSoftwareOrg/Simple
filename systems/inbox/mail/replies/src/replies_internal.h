#ifndef SYSTEMS_INBOX_MAIL_REPLIES_SRC_REPLIES_INTERNAL_H
#define SYSTEMS_INBOX_MAIL_REPLIES_SRC_REPLIES_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/inbox/mail/replies/replies.h"

static const uint32_t MAIL_REPLY_NO_SLOT = 0xFFFFFFFFU;

__attribute__((warn_unused_result)) const mail_replies_book *replies_read_book(const ev_view *view);

__attribute__((warn_unused_result)) bool replies_emit_mail_reply_drafted(ev_out *out, const mail_reply_drafted *event);
__attribute__((warn_unused_result)) bool replies_emit_mail_reply_edited(ev_out *out, const mail_reply_revised *event);
__attribute__((warn_unused_result)) bool replies_emit_mail_reply_rewritten(ev_out *out, const mail_reply_revised *event);
__attribute__((warn_unused_result)) bool replies_emit_mail_reply_approved(ev_out *out, const mail_reply_approved *event);
__attribute__((warn_unused_result)) bool replies_emit_mail_reply_ready(ev_out *out, const mail_reply_ready *event);
__attribute__((warn_unused_result)) bool replies_emit_mail_reply_resolved(ev_out *out, const mail_reply_resolved *event);
__attribute__((warn_unused_result)) bool replies_emit_mail_reply_withdrawn(ev_out *out, const mail_reply_withdrawn *event);
__attribute__((warn_unused_result)) bool replies_emit_mail_answer_window_set(ev_out *out, const mail_answer_window_set *event);
__attribute__((warn_unused_result)) bool replies_emit_mail_reply_rejected(ev_out *out, const mail_reply_rejected *event);
__attribute__((warn_unused_result)) bool replies_emit_mail_mark_answered(ev_out *out, const mail_mark_state *event);
__attribute__((warn_unused_result)) bool replies_emit_mail_message_removed(ev_out *out, const mail_message_removed *event);

__attribute__((warn_unused_result)) bool mail_reply_older(const mail_reply_slot *left, const mail_reply_slot *right);
__attribute__((warn_unused_result)) bool mail_reply_closed_older(const mail_reply_slot *left, const mail_reply_slot *right);
__attribute__((warn_unused_result)) bool mail_reply_removal_older(const mail_reply_removal_item *left, const mail_reply_removal_item *right);
__attribute__((warn_unused_result)) bool mail_reply_thread_older(const mail_reply_thread_slot *left, const mail_reply_thread_slot *right);
__attribute__((warn_unused_result)) uint8_t mail_reply_window_check(const mail_replies_book *book, const mail_reply_thread_slot *thread,
                                                                    int64_t now_utc, int64_t *out_closes_utc);
__attribute__((warn_unused_result)) uint16_t mail_reply_draft_days(const mail_replies_book *book, uint8_t channel);
__attribute__((warn_unused_result)) uint16_t mail_reply_approved_days(const mail_replies_book *book, uint8_t channel);
__attribute__((warn_unused_result)) bool mail_reply_next_removal_after(const mail_replies_book *book, int64_t now_utc,
                                                                       const mail_reply_removal_item *after,
                                                                       mail_reply_removal_item *out_item);

__attribute__((warn_unused_result)) uint32_t mail_reply_find_slot(const mail_replies_book *book, const uint8_t reply_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t mail_reply_find_free_slot(const mail_replies_book *book);
__attribute__((warn_unused_result)) uint32_t mail_reply_find_evict_slot(const mail_replies_book *book);
__attribute__((warn_unused_result)) uint32_t mail_reply_find_thread_slot(const mail_replies_book *book, const uint8_t thread_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t mail_reply_find_free_thread(const mail_replies_book *book);
__attribute__((warn_unused_result)) uint32_t mail_reply_find_evict_thread(const mail_replies_book *book);
void mail_reply_recount(mail_replies_book *book);
void mail_reply_record_recent(mail_reply_thread_slot *thread, const uint8_t message_id[MAIL_ID_BYTES],
                              const uint8_t ext_id_hash[MAIL_HASH_BYTES], int64_t received_utc);
void mail_reply_remove_recent(mail_replies_book *book, const uint8_t message_id[MAIL_ID_BYTES]);
void mail_reply_remove_recent_and_mark(mail_replies_book *book, const uint8_t message_id[MAIL_ID_BYTES]);
void mail_reply_record_removed_hash(mail_replies_book *book, const uint8_t hash[MAIL_HASH_BYTES]);
void mail_reply_apply_swept_slot(mail_replies_book *book, mail_reply_slot *item, int64_t removed_utc);
void mail_reply_emit_superseded_drafts(const mail_replies_book *book, const mail_reply_slot *approved,
                                       int64_t now_utc, ev_out *out);
void mail_reply_emit_withdrawn_sweep(const mail_reply_slot *item, int64_t now_utc, ev_out *out);

void replies_on_draft(const ev_view *view, const ev_head *head, const mail_reply_draft *event, ev_out *out);
void replies_on_edit(const ev_view *view, const ev_head *head, const mail_reply_edit *event, ev_out *out);
void replies_on_rewrite(const ev_view *view, const ev_head *head, const mail_reply_rewrite *event, ev_out *out);
void replies_on_approve(const ev_view *view, const ev_head *head, const mail_reply_approve *event, ev_out *out);
void replies_on_withdraw(const ev_view *view, const ev_head *head, const mail_reply_withdraw *event, ev_out *out);
void replies_on_resolve_unknown(const ev_view *view, const ev_head *head,
                                const mail_reply_resolve_unknown *event, ev_out *out);
void replies_on_set_window(const ev_view *view, const ev_head *head,
                           const mail_answer_window_set *event, ev_out *out);
void replies_on_reply_sent(const ev_view *view, const ev_head *head, const mail_reply_sent *event, ev_out *out);
void replies_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);

void replies_book_on_thread_opened(void *state, const ev_head *head, const mail_thread_opened *event);
void replies_book_on_message_received(void *state, const ev_head *head, const mail_message_received *event);
void replies_book_on_message_answered(void *state, const ev_head *head, const mail_state_changed *event);
void replies_book_on_message_dropped(void *state, const ev_head *head, const mail_state_changed *event);
void replies_book_on_message_removed(void *state, const ev_head *head, const mail_message_removed *event);
void replies_book_on_reply_drafted(void *state, const ev_head *head, const mail_reply_drafted *event);
void replies_book_on_reply_edited(void *state, const ev_head *head, const mail_reply_revised *event);
void replies_book_on_reply_rewritten(void *state, const ev_head *head, const mail_reply_revised *event);
void replies_book_on_reply_approved(void *state, const ev_head *head, const mail_reply_approved *event);
void replies_book_on_reply_ready(void *state, const ev_head *head, const mail_reply_ready *event);
void replies_book_on_reply_unsupported(void *state, const ev_head *head, const mail_reply_unsupported *event);
void replies_book_on_reply_sent(void *state, const ev_head *head, const mail_reply_sent *event);
void replies_book_on_reply_failed(void *state, const ev_head *head, const mail_reply_failed *event);
void replies_book_on_reply_unknown(void *state, const ev_head *head, const mail_reply_unknown *event);
void replies_book_on_reply_resolved(void *state, const ev_head *head, const mail_reply_resolved *event);
void replies_book_on_reply_withdrawn(void *state, const ev_head *head, const mail_reply_withdrawn *event);
void replies_book_on_answer_window_set(void *state, const ev_head *head, const mail_answer_window_set *event);
void replies_book_on_reply_rejected(void *state, const ev_head *head, const mail_reply_rejected *event);
void replies_book_on_receive_message(void *state, const ev_head *head, const mail_receive_message *event);
void replies_book_on_receive_window(void *state, const ev_head *head, const mail_receive_window *event);
void replies_book_on_retention_set(void *state, const ev_head *head, const mail_retention_set *event);
void replies_book_on_thread_erased(void *state, const ev_head *head, const mail_thread_erased *event);

#endif
