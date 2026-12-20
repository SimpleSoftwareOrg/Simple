#include <string.h>

#include "systems/inbox/mail/replies/src/replies_internal.h"

static void reply_reject(ev_out *out, const uint8_t subject[MAIL_ID_BYTES], uint8_t reason, int64_t detail_utc) {
    mail_reply_rejected fact;
    memset(&fact, 0, sizeof fact);
    if (subject != NULL) memcpy(fact.subject, subject, MAIL_ID_BYTES);
    fact.detail_utc = detail_utc;
    fact.reason = reason;
    (void)replies_emit_mail_reply_rejected(out, &fact);
}

static uint8_t check_draft_input(const mail_reply_draft *event) {
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (event->text_bytes > MAIL_TEXT_BYTES_MAX) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (mail_reply_all_zero(event->thread_id, MAIL_ID_BYTES)) return MAIL_REPLY_REJECT_THREAD_UNKNOWN;
    if (mail_reply_all_zero(event->text_hash, MAIL_HASH_BYTES)) return MAIL_REPLY_REJECT_BAD_HASH;
    if (mail_reply_all_zero(event->nonce, MAIL_ID_BYTES)) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (event->author_kind != MAIL_AUTHOR_PERSON && event->author_kind != MAIL_AUTHOR_MODEL) {
        return MAIL_REPLY_REJECT_BAD_AUTHOR;
    }
    if (!mail_reply_valid_author(event->author_kind, event->person)) return MAIL_REPLY_REJECT_PERSON_REQUIRED;
    return 0;
}

static bool has_reply_room(const mail_replies_book *book) {
    if (mail_reply_find_free_slot(book) != MAIL_REPLY_NO_SLOT) return true;
    return mail_reply_find_evict_slot(book) != MAIL_REPLY_NO_SLOT;
}

static void fill_drafted_fact(mail_reply_drafted *fact, const mail_reply_draft *event,
                              const mail_reply_thread_slot *thread, int64_t now_utc) {
    memset(fact, 0, sizeof *fact);
    memcpy(fact->thread_id, thread->thread_id, MAIL_ID_BYTES);
    memcpy(fact->recipient_mark_hash, thread->recipient_mark_hash, MAIL_HASH_BYTES);
    memcpy(fact->text_hash, event->text_hash, MAIL_HASH_BYTES);
    fact->created_utc = now_utc;
    fact->text_bytes = event->text_bytes;
    fact->person = event->person;
    fact->channel = thread->channel;
    fact->author_kind = event->author_kind;
    fact->disclosure = event->author_kind == MAIL_AUTHOR_MODEL ? 1 : 0;
}

static uint8_t resolve_draft_target(const mail_replies_book *book, const mail_reply_draft *event,
                                    const mail_reply_thread_slot **out_thread,
                                    uint8_t out_reply_id[MAIL_ID_BYTES]) {
    uint8_t problem = check_draft_input(event);
    if (problem != 0) return problem;
    const mail_reply_thread_slot *thread = mail_replies_find_thread(book, event->thread_id);
    if (thread == NULL || thread->mark_set == 0) return MAIL_REPLY_REJECT_THREAD_UNKNOWN;
    if (!mail_replies_derive_id(event->thread_id, event->nonce, out_reply_id)) return MAIL_REPLY_REJECT_BAD_INPUT;
    *out_thread = thread;
    return 0;
}

void replies_on_draft(const ev_view *view, const ev_head *head, const mail_reply_draft *event, ev_out *out) {
    const mail_replies_book *book = replies_read_book(view);
    const mail_reply_thread_slot *thread = NULL;
    uint8_t reply_id[MAIL_ID_BYTES] = {0};
    mail_reply_drafted fact;
    if (book == NULL || head == NULL || event == NULL || out == NULL) return;
    uint8_t problem = resolve_draft_target(book, event, &thread, reply_id);
    if (problem != 0) {
        reply_reject(out, event->thread_id, problem, 0);
        return;
    }
    if (mail_reply_find_slot(book, reply_id) != MAIL_REPLY_NO_SLOT) return;
    if (!has_reply_room(book)) {
        reply_reject(out, reply_id, MAIL_REPLY_REJECT_FULL, 0);
        return;
    }
    fill_drafted_fact(&fact, event, thread, mail_reply_time_seconds(head->time_us));
    memcpy(fact.reply_id, reply_id, MAIL_ID_BYTES);
    (void)replies_emit_mail_reply_drafted(out, &fact);
}

static uint8_t check_editable_slot(const mail_replies_book *book, const uint8_t reply_id[MAIL_ID_BYTES],
                                   const mail_reply_slot **out_slot) {
    const mail_reply_slot *slot = mail_replies_find(book, reply_id);
    if (slot == NULL) return MAIL_REPLY_REJECT_NOT_FOUND;
    if (slot->swept != 0U) return MAIL_REPLY_REJECT_BAD_TRANSITION;
    if (slot->state == MAIL_REPLY_STATE_UNKNOWN) return MAIL_REPLY_REJECT_UNKNOWN_LOCKED;
    if (!mail_replies_can_move(slot->state, MAIL_REPLY_STATE_DRAFTED)) return MAIL_REPLY_REJECT_BAD_TRANSITION;
    if (slot->revision == UINT32_MAX) return MAIL_REPLY_REJECT_BAD_INPUT;
    *out_slot = slot;
    return 0;
}

static uint8_t check_edit_input(const mail_replies_book *book, const mail_reply_edit *event,
                                const mail_reply_slot **out_slot) {
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (event->text_bytes > MAIL_TEXT_BYTES_MAX) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (mail_reply_all_zero(event->text_hash, MAIL_HASH_BYTES)) return MAIL_REPLY_REJECT_BAD_HASH;
    if (event->author_kind != MAIL_AUTHOR_PERSON && event->author_kind != MAIL_AUTHOR_MODEL) {
        return MAIL_REPLY_REJECT_BAD_AUTHOR;
    }
    if (!mail_reply_valid_author(event->author_kind, event->person)) return MAIL_REPLY_REJECT_PERSON_REQUIRED;
    return check_editable_slot(book, event->reply_id, out_slot);
}

static void init_revised_fact(mail_reply_revised *fact, const mail_reply_slot *slot,
                              const uint8_t text_hash[MAIL_HASH_BYTES], int64_t now_utc) {
    memset(fact, 0, sizeof *fact);
    memcpy(fact->reply_id, slot->reply_id, MAIL_ID_BYTES);
    memcpy(fact->text_hash, text_hash, MAIL_HASH_BYTES);
    fact->changed_utc = now_utc;
    fact->revision = slot->revision + 1U;
}

void replies_on_edit(const ev_view *view, const ev_head *head, const mail_reply_edit *event, ev_out *out) {
    const mail_replies_book *book = replies_read_book(view);
    const mail_reply_slot *slot = NULL;
    mail_reply_revised fact;
    if (book == NULL || head == NULL || event == NULL || out == NULL) return;
    uint8_t problem = check_edit_input(book, event, &slot);
    if (problem != 0) {
        reply_reject(out, event->reply_id, problem, 0);
        return;
    }
    init_revised_fact(&fact, slot, event->text_hash, mail_reply_time_seconds(head->time_us));
    fact.text_bytes = event->text_bytes;
    fact.person = event->person;
    fact.author_kind = event->author_kind;
    fact.disclosure = (slot->model_drafted != 0U || slot->disclosure != 0U ||
                       event->author_kind == MAIL_AUTHOR_MODEL) ? 1U : 0U;
    (void)replies_emit_mail_reply_edited(out, &fact);
}

static uint8_t check_rewrite_input(const mail_replies_book *book, const mail_reply_rewrite *event,
                                   const mail_reply_slot **out_slot) {
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (event->text_bytes > MAIL_TEXT_BYTES_MAX) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (event->person == 0) return MAIL_REPLY_REJECT_PERSON_REQUIRED;
    if (mail_reply_all_zero(event->text_hash, MAIL_HASH_BYTES)) return MAIL_REPLY_REJECT_BAD_HASH;
    uint8_t problem = check_editable_slot(book, event->reply_id, out_slot);
    if (problem != 0) return problem;
    if (memcmp(event->text_hash, (*out_slot)->text_hash, MAIL_HASH_BYTES) == 0) return MAIL_REPLY_REJECT_SAME_HASH;
    return 0;
}

void replies_on_rewrite(const ev_view *view, const ev_head *head, const mail_reply_rewrite *event, ev_out *out) {
    const mail_replies_book *book = replies_read_book(view);
    const mail_reply_slot *slot = NULL;
    mail_reply_revised fact;
    if (book == NULL || head == NULL || event == NULL || out == NULL) return;
    uint8_t problem = check_rewrite_input(book, event, &slot);
    if (problem != 0) {
        reply_reject(out, event->reply_id, problem, 0);
        return;
    }
    init_revised_fact(&fact, slot, event->text_hash, mail_reply_time_seconds(head->time_us));
    fact.text_bytes = event->text_bytes;
    fact.person = event->person;
    fact.author_kind = MAIL_AUTHOR_PERSON;
    fact.disclosure = (slot->model_drafted != 0U || slot->disclosure != 0U) ? 1U : 0U;
    (void)replies_emit_mail_reply_rewritten(out, &fact);
}

static uint8_t check_approve_slot(const mail_replies_book *book, const mail_reply_approve *event,
                                  const mail_reply_slot **out_slot) {
    const mail_reply_slot *slot = mail_replies_find(book, event->reply_id);
    if (slot == NULL) return MAIL_REPLY_REJECT_NOT_FOUND;
    if (slot->swept != 0U) return MAIL_REPLY_REJECT_BAD_TRANSITION;
    if (slot->disclosure != slot->model_drafted) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (slot->state == MAIL_REPLY_STATE_UNKNOWN) return MAIL_REPLY_REJECT_UNKNOWN_LOCKED;
    if (!mail_replies_can_move(slot->state, MAIL_REPLY_STATE_APPROVED)) return MAIL_REPLY_REJECT_BAD_TRANSITION;
    if (event->revision != slot->revision) return MAIL_REPLY_REJECT_HASH_MISMATCH;
    if (memcmp(event->expected_hash, slot->text_hash, MAIL_HASH_BYTES) != 0) return MAIL_REPLY_REJECT_HASH_MISMATCH;
    if (mail_replies_in_flight(book, slot->thread_id) != NULL) return MAIL_REPLY_REJECT_IN_FLIGHT;
    *out_slot = slot;
    return 0;
}

static uint8_t check_approve_state(const mail_replies_book *book, const mail_reply_approve *event,
                                   const mail_reply_slot **out_slot) {
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (event->person == 0) return MAIL_REPLY_REJECT_PERSON_REQUIRED;
    if (event->revision == 0) return MAIL_REPLY_REJECT_BAD_INPUT;
    return check_approve_slot(book, event, out_slot);
}

static void fill_ready_fact(mail_reply_ready *ready, const mail_reply_slot *slot, uint32_t person, int64_t now_utc) {
    memset(ready, 0, sizeof *ready);
    memcpy(ready->reply_id, slot->reply_id, MAIL_ID_BYTES);
    memcpy(ready->thread_id, slot->thread_id, MAIL_ID_BYTES);
    memcpy(ready->recipient_mark_hash, slot->recipient_mark_hash, MAIL_HASH_BYTES);
    memcpy(ready->text_hash, slot->text_hash, MAIL_HASH_BYTES);
    ready->ready_utc = now_utc;
    ready->revision = slot->revision;
    ready->text_bytes = slot->text_bytes;
    ready->approved_by = person;
    ready->channel = slot->channel;
    ready->disclosure = (slot->model_drafted != 0U || slot->disclosure != 0U) ? 1U : 0U;
}

static void emit_approved_and_ready(const mail_reply_slot *slot, uint32_t person, int64_t now_utc, ev_out *out) {
    mail_reply_approved approved;
    mail_reply_ready ready;
    memset(&approved, 0, sizeof approved);
    memcpy(approved.reply_id, slot->reply_id, MAIL_ID_BYTES);
    memcpy(approved.approved_hash, slot->text_hash, MAIL_HASH_BYTES);
    approved.approved_utc = now_utc;
    approved.revision = slot->revision;
    approved.person = person;
    approved.disclosure = (slot->model_drafted != 0U || slot->disclosure != 0U) ? 1U : 0U;
    if (!replies_emit_mail_reply_approved(out, &approved)) return;
    fill_ready_fact(&ready, slot, person, now_utc);
    (void)replies_emit_mail_reply_ready(out, &ready);
}

static uint8_t check_approve_window(const mail_replies_book *book, const mail_reply_slot *slot,
                                    int64_t now_utc, int64_t *out_closes_utc) {
    const mail_reply_thread_slot *thread = mail_replies_find_thread(book, slot->thread_id);
    if (thread == NULL || thread->has_inbound == 0) return MAIL_REPLY_REJECT_THREAD_UNKNOWN;
    return mail_reply_window_check(book, thread, now_utc, out_closes_utc);
}

void replies_on_approve(const ev_view *view, const ev_head *head, const mail_reply_approve *event, ev_out *out) {
    const mail_replies_book *book = replies_read_book(view);
    const mail_reply_slot *slot = NULL;
    int64_t closes_utc = 0;
    if (book == NULL || head == NULL || event == NULL || out == NULL) return;
    uint8_t problem = check_approve_state(book, event, &slot);
    if (problem != 0) {
        reply_reject(out, event->reply_id, problem, 0);
        return;
    }
    int64_t now_utc = mail_reply_time_seconds(head->time_us);
    problem = check_approve_window(book, slot, now_utc, &closes_utc);
    if (problem != 0) {
        reply_reject(out, slot->reply_id, problem, closes_utc);
        return;
    }
    emit_approved_and_ready(slot, event->person, now_utc, out);
    mail_reply_emit_superseded_drafts(book, slot, now_utc, out);
}

static uint8_t check_withdraw_input(const mail_replies_book *book, const mail_reply_withdraw *event) {
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (event->person == 0) return MAIL_REPLY_REJECT_PERSON_REQUIRED;
    const mail_reply_slot *slot = mail_replies_find(book, event->reply_id);
    if (slot == NULL) return MAIL_REPLY_REJECT_NOT_FOUND;
    if (slot->state == MAIL_REPLY_STATE_UNKNOWN) return MAIL_REPLY_REJECT_UNKNOWN_LOCKED;
    if (!mail_replies_can_move(slot->state, MAIL_REPLY_STATE_WITHDRAWN)) return MAIL_REPLY_REJECT_BAD_TRANSITION;
    return 0;
}

void replies_on_withdraw(const ev_view *view, const ev_head *head, const mail_reply_withdraw *event, ev_out *out) {
    const mail_replies_book *book = replies_read_book(view);
    mail_reply_withdrawn fact;
    if (book == NULL || head == NULL || event == NULL || out == NULL) return;
    uint8_t problem = check_withdraw_input(book, event);
    if (problem != 0) {
        reply_reject(out, event->reply_id, problem, 0);
        return;
    }
    int64_t now_utc = mail_reply_time_seconds(head->time_us);
    memset(&fact, 0, sizeof fact);
    memcpy(fact.reply_id, event->reply_id, MAIL_ID_BYTES);
    fact.withdrawn_utc = now_utc;
    fact.person = event->person;
    if (replies_emit_mail_reply_withdrawn(out, &fact)) {
        mail_reply_emit_withdrawn_sweep(mail_replies_find(book, event->reply_id), now_utc, out);
    }
}

static void emit_mark_answered_for_reply(const mail_replies_book *book, const mail_reply_slot *slot,
                                         uint32_t person, ev_out *out) {
    const mail_reply_thread_slot *thread = mail_replies_find_thread(book, slot->thread_id);
    if (thread == NULL || person == 0) return;
    uint32_t count = thread->recent_count <= MAIL_REPLIES_MARK_BATCH ? thread->recent_count : MAIL_REPLIES_MARK_BATCH;
    for (uint32_t index = 0; index < count; index++) {
        if (slot->approved_utc > 0 && thread->recent[index].received_utc > slot->approved_utc) continue;
        mail_mark_state req;
        memset(&req, 0, sizeof req);
        memcpy(req.message_id, thread->recent[index].message_id, MAIL_ID_BYTES);
        req.person = person;
        (void)replies_emit_mail_mark_answered(out, &req);
    }
}

static uint8_t check_resolve_input(const mail_replies_book *book, const mail_reply_resolve_unknown *event,
                                   const mail_reply_slot **out_slot) {
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (event->person == 0) return MAIL_REPLY_REJECT_PERSON_REQUIRED;
    if (event->resolution != MAIL_RESOLVE_SENT && event->resolution != MAIL_RESOLVE_NOT_SENT) {
        return MAIL_REPLY_REJECT_BAD_INPUT;
    }
    const mail_reply_slot *slot = mail_replies_find(book, event->reply_id);
    if (slot == NULL) return MAIL_REPLY_REJECT_NOT_FOUND;
    if (slot->state != MAIL_REPLY_STATE_UNKNOWN) return MAIL_REPLY_REJECT_BAD_TRANSITION;
    *out_slot = slot;
    return 0;
}

void replies_on_resolve_unknown(const ev_view *view, const ev_head *head,
                                const mail_reply_resolve_unknown *event, ev_out *out) {
    const mail_replies_book *book = replies_read_book(view);
    const mail_reply_slot *slot = NULL;
    if (book == NULL || head == NULL || event == NULL || out == NULL) return;
    uint8_t problem = check_resolve_input(book, event, &slot);
    if (problem != 0) {
        reply_reject(out, event->reply_id, problem, 0);
        return;
    }
    mail_reply_resolved fact;
    memset(&fact, 0, sizeof fact);
    memcpy(fact.reply_id, slot->reply_id, MAIL_ID_BYTES);
    memcpy(fact.far_id_hash, event->far_id_hash, MAIL_HASH_BYTES);
    fact.resolved_utc = mail_reply_time_seconds(head->time_us);
    fact.person = event->person;
    fact.resolution = event->resolution;
    if (!replies_emit_mail_reply_resolved(out, &fact)) return;
    if (event->resolution == MAIL_RESOLVE_SENT) emit_mark_answered_for_reply(book, slot, event->person, out);
}

void replies_on_set_window(const ev_view *view, const ev_head *head,
                           const mail_answer_window_set *event, ev_out *out) {
    const mail_replies_book *book = replies_read_book(view);
    uint8_t subject[MAIL_ID_BYTES] = {0};
    (void)head;
    if (book == NULL || event == NULL || out == NULL) return;
    subject[0] = event->channel;
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) {
        reply_reject(out, subject, MAIL_REPLY_REJECT_BAD_INPUT, 0);
        return;
    }
    if (!mail_reply_valid_channel(event->channel)) {
        reply_reject(out, subject, MAIL_REPLY_REJECT_BAD_CHANNEL, 0);
        return;
    }
    if (event->window_s > MAIL_ANSWER_WINDOW_MAX_S) {
        reply_reject(out, subject, MAIL_REPLY_REJECT_BAD_WINDOW, 0);
        return;
    }
    (void)replies_emit_mail_answer_window_set(out, event);
}

static uint8_t check_reply_sent_input(const mail_replies_book *book, const mail_reply_sent *event,
                                      const mail_reply_slot **out_slot) {
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return MAIL_REPLY_REJECT_BAD_INPUT;
    if (mail_reply_all_zero(event->far_id_hash, MAIL_HASH_BYTES)) return MAIL_REPLY_REJECT_BAD_HASH;
    const mail_reply_slot *slot = mail_replies_find(book, event->reply_id);
    if (slot == NULL) return MAIL_REPLY_REJECT_NOT_FOUND;
    if (slot->state != MAIL_REPLY_STATE_READY) return MAIL_REPLY_REJECT_BAD_TRANSITION;
    *out_slot = slot;
    return 0;
}

void replies_on_reply_sent(const ev_view *view, const ev_head *head, const mail_reply_sent *event, ev_out *out) {
    const mail_replies_book *book = replies_read_book(view);
    const mail_reply_slot *slot = NULL;
    (void)head;
    if (book == NULL || event == NULL || out == NULL) return;
    uint8_t problem = check_reply_sent_input(book, event, &slot);
    if (problem != 0) {
        reply_reject(out, event->reply_id, problem, 0);
        return;
    }
    emit_mark_answered_for_reply(book, slot, slot->approved_by, out);
}
