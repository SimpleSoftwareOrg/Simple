#include <string.h>

#include "systems/inbox/mail/replies/src/replies_internal.h"

static uint32_t ensure_thread_slot(mail_replies_book *book, const uint8_t thread_id[MAIL_ID_BYTES],
                                   uint8_t channel, int64_t when_utc) {
    uint32_t slot = mail_reply_find_thread_slot(book, thread_id);
    if (slot != MAIL_REPLY_NO_SLOT) return slot;
    slot = mail_reply_find_free_thread(book);
    if (slot == MAIL_REPLY_NO_SLOT) {
        slot = mail_reply_find_evict_thread(book);
        if (slot == MAIL_REPLY_NO_SLOT) return MAIL_REPLY_NO_SLOT;
    }
    memset(&book->threads[slot], 0, sizeof book->threads[slot]);
    memcpy(book->threads[slot].thread_id, thread_id, MAIL_ID_BYTES);
    book->threads[slot].opened_utc = when_utc;
    book->threads[slot].channel = channel;
    book->threads[slot].used = 1;
    mail_reply_recount(book);
    return slot;
}

void replies_book_on_thread_opened(void *state, const ev_head *head, const mail_thread_opened *event) {
    replies_state *holder = state;
    (void)head;
    if (!mail_reply_valid_channel(event->channel) || mail_reply_all_zero(event->thread_id, MAIL_ID_BYTES)) return;
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return;
    (void)ensure_thread_slot(&holder->book, event->thread_id, event->channel, event->opened_utc);
}

static void record_inbound_on_thread(mail_reply_thread_slot *thread, const mail_message_received *event,
                                     const uint8_t ext_id_hash[MAIL_HASH_BYTES]) {
    if (thread->mark_set == 0) {
        memcpy(thread->recipient_mark_hash, event->sender_hash, MAIL_HASH_BYTES);
        thread->mark_set = 1;
    }
    if (thread->has_inbound == 0 || event->received_utc >= thread->last_inbound_utc) {
        thread->last_inbound_utc = event->received_utc;
        thread->has_inbound = 1;
        memcpy(thread->last_inbound_id, event->message_id, MAIL_ID_BYTES);
        if (ext_id_hash != NULL) memcpy(thread->last_ext_id_hash, ext_id_hash, MAIL_HASH_BYTES);
        else memset(thread->last_ext_id_hash, 0, MAIL_HASH_BYTES);
    }
    mail_reply_record_recent(thread, event->message_id, ext_id_hash, event->received_utc);
}

static const uint8_t *take_pending_ext(mail_replies_book *book, const mail_message_received *event,
                                       uint8_t out_hash[MAIL_HASH_BYTES]) {
    const mail_reply_pending_ext *pending = &book->pending_ext;
    bool matched = pending->used != 0 && pending->channel == event->channel &&
                   memcmp(pending->message_id, event->message_id, MAIL_ID_BYTES) == 0;
    if (matched) memcpy(out_hash, pending->ext_id_hash, MAIL_HASH_BYTES);
    memset(&book->pending_ext, 0, sizeof book->pending_ext);
    return matched ? out_hash : NULL;
}

void replies_book_on_message_received(void *state, const ev_head *head, const mail_message_received *event) {
    replies_state *holder = state;
    mail_replies_book *book = &holder->book;
    uint8_t ext_buf[MAIL_HASH_BYTES];
    const uint8_t *ext_hash;
    (void)head;
    if (!mail_reply_valid_channel(event->channel) || event->text_bytes > MAIL_TEXT_BYTES_MAX) return;
    if (mail_reply_all_zero(event->thread_id, MAIL_ID_BYTES) || mail_reply_all_zero(event->message_id, MAIL_ID_BYTES)) return;
    if (mail_reply_all_zero(event->sender_hash, MAIL_HASH_BYTES) || !mail_reply_all_zero(event->reserved, sizeof event->reserved)) return;
    ext_hash = take_pending_ext(book, event, ext_buf);
    uint32_t slot = ensure_thread_slot(book, event->thread_id, event->channel, event->received_utc);
    if (slot == MAIL_REPLY_NO_SLOT || book->threads[slot].channel != event->channel) return;
    record_inbound_on_thread(&book->threads[slot], event, ext_hash);
}

void replies_book_on_message_answered(void *state, const ev_head *head, const mail_state_changed *event) {
    replies_state *holder = state;
    (void)head;
    if (!mail_reply_valid_channel(event->channel)) return;
    mail_reply_remove_recent(&holder->book, event->message_id);
}

void replies_book_on_message_dropped(void *state, const ev_head *head, const mail_state_changed *event) {
    replies_state *holder = state;
    (void)head;
    if (!mail_reply_valid_channel(event->channel)) return;
    mail_reply_remove_recent_and_mark(&holder->book, event->message_id);
}

void replies_book_on_message_removed(void *state, const ev_head *head, const mail_message_removed *event) {
    replies_state *holder = state;
    mail_replies_book *book = &holder->book;
    uint32_t slot;
    (void)head;
    if (!mail_reply_valid_channel(event->channel)) return;
    if (event->reason < MAIL_REMOVE_OPEN_RETENTION || event->reason > MAIL_REMOVE_CLOSED_RETENTION) return;
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return;
    slot = mail_reply_find_slot(book, event->message_id);
    if (slot != MAIL_REPLY_NO_SLOT) { mail_reply_apply_swept_slot(book, &book->replies[slot], event->removed_utc); return; }
    mail_reply_remove_recent_and_mark(book, event->message_id);
}

static bool valid_drafted_thread(const mail_replies_book *book, const mail_reply_drafted *event) {
    if (mail_reply_find_slot(book, event->reply_id) != MAIL_REPLY_NO_SLOT) return false;
    const mail_reply_thread_slot *thread = mail_replies_find_thread(book, event->thread_id);
    if (thread == NULL || thread->mark_set == 0 || thread->channel != event->channel) return false;
    return memcmp(event->recipient_mark_hash, thread->recipient_mark_hash, MAIL_HASH_BYTES) == 0;
}

static bool valid_drafted_event(const mail_replies_book *book, const mail_reply_drafted *event) {
    uint8_t expect_disc = event->author_kind == MAIL_AUTHOR_MODEL ? 1 : 0;
    if (!mail_reply_valid_channel(event->channel) || !mail_reply_valid_author(event->author_kind, event->person)) return false;
    if (event->disclosure != expect_disc || event->text_bytes > MAIL_TEXT_BYTES_MAX) return false;
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return false;
    if (mail_reply_all_zero(event->reply_id, MAIL_ID_BYTES) || mail_reply_all_zero(event->text_hash, MAIL_HASH_BYTES)) return false;
    return valid_drafted_thread(book, event);
}

static void fill_drafted_slot(mail_reply_slot *slot, const mail_reply_drafted *event) {
    memset(slot, 0, sizeof *slot);
    memcpy(slot->reply_id, event->reply_id, MAIL_ID_BYTES);
    memcpy(slot->thread_id, event->thread_id, MAIL_ID_BYTES);
    memcpy(slot->recipient_mark_hash, event->recipient_mark_hash, MAIL_HASH_BYTES);
    memcpy(slot->text_hash, event->text_hash, MAIL_HASH_BYTES);
    slot->created_utc = event->created_utc;
    slot->changed_utc = event->created_utc;
    slot->revision = 1;
    slot->text_bytes = event->text_bytes;
    slot->author_person = event->person;
    slot->channel = event->channel;
    slot->author_kind = event->author_kind;
    slot->disclosure = event->disclosure;
    slot->model_drafted = event->author_kind == MAIL_AUTHOR_MODEL ? 1U : 0U;
    slot->disclosure_version = slot->model_drafted != 0U ? MAIL_REPLIES_DISCLOSURE_VERSION : 0U;
    slot->state = MAIL_REPLY_STATE_DRAFTED;
}

void replies_book_on_reply_drafted(void *state, const ev_head *head, const mail_reply_drafted *event) {
    replies_state *holder = state;
    mail_replies_book *book = &holder->book;
    (void)head;
    if (!valid_drafted_event(book, event)) return;
    uint32_t slot = mail_reply_find_free_slot(book);
    if (slot == MAIL_REPLY_NO_SLOT) {
        slot = mail_reply_find_evict_slot(book);
        if (slot == MAIL_REPLY_NO_SLOT) return;
        mail_reply_bump_counter(&book->evicted_count);
    }
    fill_drafted_slot(&book->replies[slot], event);
    mail_reply_recount(book);
}

static uint8_t next_disclosure_version(uint8_t existing, uint8_t disclosure) {
    if (disclosure == 0U) return 0U;
    return existing != 0U ? existing : MAIL_REPLIES_DISCLOSURE_VERSION;
}

static void apply_revised_to_slot(mail_reply_slot *slot, const mail_reply_revised *event, uint8_t disclosure) {
    memcpy(slot->text_hash, event->text_hash, MAIL_HASH_BYTES);
    slot->changed_utc = event->changed_utc;
    slot->revision = event->revision;
    slot->text_bytes = event->text_bytes;
    slot->author_person = event->person;
    slot->author_kind = event->author_kind;
    slot->disclosure = disclosure;
    slot->model_drafted = disclosure;
    slot->disclosure_version = next_disclosure_version(slot->disclosure_version, disclosure);
    slot->state = MAIL_REPLY_STATE_DRAFTED;
    slot->approved_by = 0;
    slot->approved_utc = 0;
    slot->closed_utc = 0;
    slot->fail_reason = 0;
    slot->unknown_reason = 0;
    memset(slot->approved_hash, 0, MAIL_HASH_BYTES);
}

static bool valid_revised_event(const mail_reply_slot *slot, const mail_reply_revised *event) {
    if (slot->swept != 0U) return false;
    if (!mail_replies_can_move(slot->state, MAIL_REPLY_STATE_DRAFTED)) return false;
    if (!mail_reply_valid_author(event->author_kind, event->person)) return false;
    if (event->revision <= slot->revision || event->text_bytes > MAIL_TEXT_BYTES_MAX) return false;
    if (mail_reply_all_zero(event->text_hash, MAIL_HASH_BYTES)) return false;
    return mail_reply_all_zero(event->reserved, sizeof event->reserved);
}

void replies_book_on_reply_edited(void *state, const ev_head *head, const mail_reply_revised *event) {
    replies_state *holder = state;
    mail_replies_book *book = &holder->book;
    (void)head;
    uint32_t slot = mail_reply_find_slot(book, event->reply_id);
    if (slot == MAIL_REPLY_NO_SLOT) return;
    mail_reply_slot *item = &book->replies[slot];
    if (!valid_revised_event(item, event)) return;
    uint8_t disclosure = (item->model_drafted != 0U || item->disclosure != 0U ||
                          event->author_kind == MAIL_AUTHOR_MODEL) ? 1U : 0U;
    if (event->disclosure != disclosure) return;
    mail_reply_record_removed_hash(book, item->text_hash);
    mail_reply_record_removed_hash(book, item->approved_hash);
    apply_revised_to_slot(item, event, disclosure);
    mail_reply_recount(book);
}

void replies_book_on_reply_rewritten(void *state, const ev_head *head, const mail_reply_revised *event) {
    replies_state *holder = state;
    mail_replies_book *book = &holder->book;
    (void)head;
    uint32_t slot = mail_reply_find_slot(book, event->reply_id);
    if (slot == MAIL_REPLY_NO_SLOT) return;
    mail_reply_slot *item = &book->replies[slot];
    if (!valid_revised_event(item, event)) return;
    uint8_t disclosure = (item->model_drafted != 0U || item->disclosure != 0U) ? 1U : 0U;
    if (event->author_kind != MAIL_AUTHOR_PERSON || event->disclosure != disclosure) return;
    if (memcmp(event->text_hash, item->text_hash, MAIL_HASH_BYTES) == 0) return;
    mail_reply_record_removed_hash(book, item->text_hash);
    mail_reply_record_removed_hash(book, item->approved_hash);
    apply_revised_to_slot(item, event, disclosure);
    mail_reply_recount(book);
}

static bool valid_approved_event(const mail_reply_slot *item, const mail_reply_approved *event) {
    if (item->swept != 0U || item->disclosure != item->model_drafted) return false;
    if (item->model_drafted != 0U && item->disclosure_version == 0U) return false;
    if (!mail_replies_can_move(item->state, MAIL_REPLY_STATE_APPROVED)) return false;
    if (event->person == 0 || event->revision != item->revision || event->disclosure != item->disclosure) return false;
    if (memcmp(event->approved_hash, item->text_hash, MAIL_HASH_BYTES) != 0) return false;
    return mail_reply_all_zero(event->reserved, sizeof event->reserved);
}

void replies_book_on_reply_approved(void *state, const ev_head *head, const mail_reply_approved *event) {
    replies_state *holder = state;
    mail_replies_book *book = &holder->book;
    (void)head;
    uint32_t slot = mail_reply_find_slot(book, event->reply_id);
    if (slot == MAIL_REPLY_NO_SLOT) return;
    mail_reply_slot *item = &book->replies[slot];
    if (!valid_approved_event(item, event)) return;
    memcpy(item->approved_hash, event->approved_hash, MAIL_HASH_BYTES);
    item->approved_by = event->person;
    item->approved_utc = event->approved_utc;
    item->changed_utc = event->approved_utc;
    item->state = MAIL_REPLY_STATE_APPROVED;
    mail_reply_recount(book);
}

static bool ready_matches_slot(const mail_reply_slot *item, const mail_reply_ready *event) {
    if (event->channel != item->channel || event->revision != item->revision) return false;
    if (event->disclosure != item->disclosure || event->approved_by != item->approved_by) return false;
    if (event->text_bytes != item->text_bytes) return false;
    if (memcmp(event->thread_id, item->thread_id, MAIL_ID_BYTES) != 0) return false;
    if (memcmp(event->recipient_mark_hash, item->recipient_mark_hash, MAIL_HASH_BYTES) != 0) return false;
    return memcmp(event->text_hash, item->text_hash, MAIL_HASH_BYTES) == 0;
}

static bool valid_ready_event(const mail_replies_book *book, const mail_reply_slot *item,
                              const mail_reply_ready *event) {
    if (item->swept != 0U || item->disclosure != item->model_drafted) return false;
    if (!mail_replies_can_move(item->state, MAIL_REPLY_STATE_READY)) return false;
    if (!ready_matches_slot(item, event)) return false;
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return false;
    return mail_replies_in_flight(book, item->thread_id) == NULL;
}

void replies_book_on_reply_ready(void *state, const ev_head *head, const mail_reply_ready *event) {
    replies_state *holder = state;
    mail_replies_book *book = &holder->book;
    (void)head;
    uint32_t slot = mail_reply_find_slot(book, event->reply_id);
    if (slot == MAIL_REPLY_NO_SLOT) return;
    mail_reply_slot *item = &book->replies[slot];
    if (!valid_ready_event(book, item, event)) return;
    item->changed_utc = event->ready_utc;
    item->state = MAIL_REPLY_STATE_READY;
    mail_reply_recount(book);
}

void replies_book_on_reply_unsupported(void *state, const ev_head *head, const mail_reply_unsupported *event) {
    replies_state *holder = state;
    uint32_t slot;
    mail_reply_slot *item;
    (void)head;
    if (event == NULL || !mail_reply_valid_channel(event->channel) || !mail_reply_all_zero(event->reserved, sizeof event->reserved)) return;
    slot = mail_reply_find_slot(&holder->book, event->reply_id);
    if (slot == MAIL_REPLY_NO_SLOT) return;
    item = &holder->book.replies[slot];
    if (item->swept != 0U || item->state != MAIL_REPLY_STATE_READY || item->channel != event->channel) return;
    item->changed_utc = event->detail_utc;
    item->state = MAIL_REPLY_STATE_APPROVED;
    mail_reply_recount(&holder->book);
}

void replies_book_on_reply_sent(void *state, const ev_head *head, const mail_reply_sent *event) {
    replies_state *holder = state;
    mail_replies_book *book = &holder->book;
    (void)head;
    uint32_t slot = mail_reply_find_slot(book, event->reply_id);
    if (slot == MAIL_REPLY_NO_SLOT) return;
    mail_reply_slot *item = &book->replies[slot];
    if (item->state != MAIL_REPLY_STATE_READY) return;
    if (mail_reply_all_zero(event->far_id_hash, MAIL_HASH_BYTES)) return;
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return;
    memcpy(item->far_id_hash, event->far_id_hash, MAIL_HASH_BYTES);
    item->changed_utc = event->sent_utc;
    item->closed_utc = event->sent_utc;
    item->state = MAIL_REPLY_STATE_SENT;
    mail_reply_recount(book);
}

void replies_book_on_reply_failed(void *state, const ev_head *head, const mail_reply_failed *event) {
    replies_state *holder = state;
    mail_replies_book *book = &holder->book;
    (void)head;
    uint32_t slot = mail_reply_find_slot(book, event->reply_id);
    if (slot == MAIL_REPLY_NO_SLOT) return;
    mail_reply_slot *item = &book->replies[slot];
    if (item->state != MAIL_REPLY_STATE_READY) return;
    if (event->reason < MAIL_REPLY_FAIL_REFUSED || event->reason > MAIL_REPLY_FAIL_WINDOW_CLOSED) return;
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return;
    item->fail_reason = event->reason;
    item->changed_utc = event->failed_utc;
    item->state = MAIL_REPLY_STATE_FAILED;
    mail_reply_recount(book);
}

void replies_book_on_reply_unknown(void *state, const ev_head *head, const mail_reply_unknown *event) {
    replies_state *holder = state;
    mail_replies_book *book = &holder->book;
    (void)head;
    uint32_t slot = mail_reply_find_slot(book, event->reply_id);
    if (slot == MAIL_REPLY_NO_SLOT) return;
    mail_reply_slot *item = &book->replies[slot];
    if (item->state != MAIL_REPLY_STATE_READY) return;
    if (event->reason < MAIL_REPLY_UNK_RESTART || event->reason > MAIL_REPLY_UNK_LEASE) return;
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return;
    item->unknown_reason = event->reason;
    item->changed_utc = event->unknown_utc;
    item->state = MAIL_REPLY_STATE_UNKNOWN;
    mail_reply_recount(book);
}

static void apply_resolution_to_slot(mail_reply_slot *item, const mail_reply_resolved *event) {
    item->resolved_by = event->person;
    item->resolved_by_person = 1;
    item->changed_utc = event->resolved_utc;
    if (event->resolution == MAIL_RESOLVE_SENT) {
        memcpy(item->far_id_hash, event->far_id_hash, MAIL_HASH_BYTES);
        item->closed_utc = event->resolved_utc;
        item->state = MAIL_REPLY_STATE_SENT;
    } else {
        item->fail_reason = MAIL_REPLY_FAIL_NOT_SENT;
        item->state = MAIL_REPLY_STATE_FAILED;
    }
}

void replies_book_on_reply_resolved(void *state, const ev_head *head, const mail_reply_resolved *event) {
    replies_state *holder = state;
    mail_replies_book *book = &holder->book;
    (void)head;
    uint32_t slot = mail_reply_find_slot(book, event->reply_id);
    if (slot == MAIL_REPLY_NO_SLOT) return;
    mail_reply_slot *item = &book->replies[slot];
    if (item->state != MAIL_REPLY_STATE_UNKNOWN || event->person == 0) return;
    if (event->resolution != MAIL_RESOLVE_SENT && event->resolution != MAIL_RESOLVE_NOT_SENT) return;
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return;
    apply_resolution_to_slot(item, event);
    mail_reply_recount(book);
}

void replies_book_on_reply_withdrawn(void *state, const ev_head *head, const mail_reply_withdrawn *event) {
    replies_state *holder = state;
    mail_replies_book *book = &holder->book;
    (void)head;
    uint32_t slot = mail_reply_find_slot(book, event->reply_id);
    if (slot == MAIL_REPLY_NO_SLOT) return;
    mail_reply_slot *item = &book->replies[slot];
    if (!mail_replies_can_move(item->state, MAIL_REPLY_STATE_WITHDRAWN)) return;
    if (event->person == 0 || !mail_reply_all_zero(event->reserved, sizeof event->reserved)) return;
    item->changed_utc = event->withdrawn_utc;
    item->closed_utc = event->withdrawn_utc;
    item->state = MAIL_REPLY_STATE_WITHDRAWN;
    mail_reply_recount(book);
}

void replies_book_on_answer_window_set(void *state, const ev_head *head, const mail_answer_window_set *event) {
    replies_state *holder = state;
    mail_replies_book *book = &holder->book;
    (void)head;
    if (!mail_reply_valid_channel(event->channel) || event->window_s > MAIL_ANSWER_WINDOW_MAX_S) return;
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return;
    mail_reply_window_slot *slot = &book->windows[event->channel - 1U];
    slot->window_s = event->window_s;
    slot->configured = 1;
    memset(slot->reserved, 0, sizeof slot->reserved);
}

void replies_book_on_reply_rejected(void *state, const ev_head *head, const mail_reply_rejected *event) {
    replies_state *holder = state;
    (void)head;
    (void)event;
    mail_reply_bump_counter(&holder->book.rejected_count);
}

static bool valid_reply_receive_for_ext(const mail_receive_message *event) {
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return false;
    if (event->text_bytes > MAIL_TEXT_BYTES_MAX || !mail_reply_valid_channel(event->channel)) return false;
    if (mail_reply_all_zero(event->ext_id_hash, MAIL_HASH_BYTES) || mail_reply_all_zero(event->thread_key_hash, MAIL_HASH_BYTES)) return false;
    return !mail_reply_all_zero(event->text_hash, MAIL_HASH_BYTES) && !mail_reply_all_zero(event->sender_hash, MAIL_HASH_BYTES);
}

void replies_book_on_receive_message(void *state, const ev_head *head, const mail_receive_message *event) {
    replies_state *holder = state;
    mail_reply_pending_ext *pending = &holder->book.pending_ext;
    (void)head;
    memset(pending, 0, sizeof *pending);
    if (!valid_reply_receive_for_ext(event)) return;
    if (!mail_reply_derive_msg_id(event->channel, event->ext_id_hash, event->thread_key_hash, pending->message_id)) return;
    if (!mail_reply_derive_thread_id(event->channel, event->thread_key_hash, pending->thread_id)) { memset(pending, 0, sizeof *pending); return; }
    memcpy(pending->ext_id_hash, event->ext_id_hash, MAIL_HASH_BYTES);
    pending->channel = event->channel;
    pending->used = 1;
}

static bool apply_window_to_thread(mail_reply_thread_slot *thread, const mail_receive_window *event) {
    uint32_t count = thread->recent_count <= MAIL_REPLIES_MARK_BATCH
                         ? thread->recent_count : (uint32_t)MAIL_REPLIES_MARK_BATCH;
    if (memcmp(thread->last_ext_id_hash, event->ext_id_hash, MAIL_HASH_BYTES) == 0) {
        thread->record_closes_utc = event->window_closes_utc;
        thread->has_record_close = 1;
        return true;
    }
    for (uint32_t index = 0; index < count; index++) {
        if (memcmp(thread->recent[index].ext_id_hash, event->ext_id_hash, MAIL_HASH_BYTES) != 0) continue;
        thread->recent[index].window_closes_utc = event->window_closes_utc;
        return true;
    }
    return false;
}

void replies_book_on_receive_window(void *state, const ev_head *head, const mail_receive_window *event) {
    replies_state *holder = state;
    mail_replies_book *book = &holder->book;
    (void)head;
    if (!mail_reply_valid_channel(event->channel) || event->window_closes_utc <= 0) return;
    if (mail_reply_all_zero(event->ext_id_hash, MAIL_HASH_BYTES)) return;
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return;
    for (uint32_t index = 0; index < MAIL_REPLIES_THREADS_CAP; index++) {
        mail_reply_thread_slot *thread = &book->threads[index];
        if (thread->used == 0 || thread->channel != event->channel) continue;
        if (apply_window_to_thread(thread, event)) return;
    }
}
