#include <string.h>

#include "systems/inbox/mail/replies/src/replies_internal.h"

void mail_reply_record_removed_hash(mail_replies_book *book, const uint8_t hash[MAIL_HASH_BYTES]) {
    uint32_t count = book->removed_count <= MAIL_REPLIES_REMOVED_HASHES_CAP
                         ? book->removed_count : (uint32_t)MAIL_REPLIES_REMOVED_HASHES_CAP;
    uint32_t slot = book->removed_next < MAIL_REPLIES_REMOVED_HASHES_CAP ? book->removed_next : 0U;
    if (mail_reply_all_zero(hash, MAIL_HASH_BYTES)) return;
    for (uint32_t index = 0; index < count; index++) {
        if (memcmp(book->removed_hashes[index], hash, MAIL_HASH_BYTES) == 0) return;
    }
    memcpy(book->removed_hashes[slot], hash, MAIL_HASH_BYTES);
    book->removed_next = (slot + 1U) % (uint32_t)MAIL_REPLIES_REMOVED_HASHES_CAP;
    book->removed_count = count < MAIL_REPLIES_REMOVED_HASHES_CAP ? count + 1U : (uint32_t)MAIL_REPLIES_REMOVED_HASHES_CAP;
}

void mail_reply_apply_swept_slot(mail_replies_book *book, mail_reply_slot *item, int64_t removed_utc) {
    if (item->swept != 0U) return;
    mail_reply_record_removed_hash(book, item->text_hash);
    mail_reply_record_removed_hash(book, item->approved_hash);
    memset(item->recipient_mark_hash, 0, MAIL_HASH_BYTES);
    item->swept = 1U;
    item->sweep_due = 0U;
    item->changed_utc = removed_utc;
}

static void mark_thread_replies_due(mail_replies_book *book, const uint8_t thread_id[MAIL_ID_BYTES],
                                    bool drafted_only) {
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        mail_reply_slot *item = &book->replies[index];
        if (item->state == MAIL_REPLY_STATE_EMPTY || item->swept != 0U) continue;
        if (drafted_only && item->state != MAIL_REPLY_STATE_DRAFTED) continue;
        if (memcmp(item->thread_id, thread_id, MAIL_ID_BYTES) != 0) continue;
        item->sweep_due = 1U;
    }
}

static bool thread_has_recent(const mail_reply_thread_slot *thread, const uint8_t message_id[MAIL_ID_BYTES]) {
    uint8_t count = thread->recent_count <= MAIL_REPLIES_MARK_BATCH ? thread->recent_count : MAIL_REPLIES_MARK_BATCH;
    for (uint8_t index = 0; index < count; index++) {
        if (memcmp(thread->recent[index].message_id, message_id, MAIL_ID_BYTES) == 0) return true;
    }
    return false;
}

void mail_reply_remove_recent_and_mark(mail_replies_book *book, const uint8_t message_id[MAIL_ID_BYTES]) {
    for (uint32_t index = 0; index < MAIL_REPLIES_THREADS_CAP; index++) {
        mail_reply_thread_slot *thread = &book->threads[index];
        if (thread->used == 0U || !thread_has_recent(thread, message_id)) continue;
        mail_reply_remove_recent(book, message_id);
        if (thread->recent_count == 0U) mark_thread_replies_due(book, thread->thread_id, true);
    }
}

void replies_book_on_retention_set(void *state, const ev_head *head, const mail_retention_set *event) {
    replies_state *holder = state;
    mail_replies_book *book = &holder->book;
    mail_reply_retention_slot *slot;
    (void)head;
    if (!mail_reply_valid_channel(event->channel)) return;
    if (!mail_reply_valid_retention(event->open_days) || !mail_reply_valid_retention(event->closed_days)) return;
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return;
    slot = &book->retention[event->channel - 1U];
    slot->open_days = event->open_days;
    slot->closed_days = event->closed_days;
    slot->configured = 1U;
    memset(slot->reserved, 0, sizeof slot->reserved);
}

void replies_book_on_thread_erased(void *state, const ev_head *head, const mail_thread_erased *event) {
    replies_state *holder = state;
    (void)head;
    if (mail_reply_all_zero(event->thread_id, MAIL_ID_BYTES) || event->person == 0U) return;
    if (!mail_reply_all_zero(event->reserved, sizeof event->reserved)) return;
    mark_thread_replies_due(&holder->book, event->thread_id, false);
}

static void emit_removed_reply_item(const mail_reply_removal_item *item, int64_t now_utc, ev_out *out) {
    mail_message_removed fact;
    memset(&fact, 0, sizeof fact);
    memcpy(fact.message_id, item->reply_id, MAIL_ID_BYTES);
    memcpy(fact.blob_hash, item->text_hash, MAIL_HASH_BYTES);
    fact.removed_utc = now_utc;
    fact.channel = item->channel;
    fact.reason = item->reason;
    (void)replies_emit_mail_message_removed(out, &fact);
}

static void emit_slot_removed(const mail_reply_slot *item, int64_t now_utc, uint8_t reason, ev_out *out) {
    mail_reply_removal_item entry;
    memset(&entry, 0, sizeof entry);
    memcpy(entry.reply_id, item->reply_id, MAIL_ID_BYTES);
    memcpy(entry.text_hash, item->text_hash, MAIL_HASH_BYTES);
    entry.channel = item->channel;
    entry.reason = reason;
    emit_removed_reply_item(&entry, now_utc, out);
}

void mail_reply_emit_superseded_drafts(const mail_replies_book *book, const mail_reply_slot *approved,
                                       int64_t now_utc, ev_out *out) {
    uint32_t emitted = 0U;
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP && emitted < MAIL_REPLIES_SWEEP_MAX; index++) {
        const mail_reply_slot *item = &book->replies[index];
        if (item->state != MAIL_REPLY_STATE_DRAFTED || item->swept != 0U) continue;
        if (memcmp(item->thread_id, approved->thread_id, MAIL_ID_BYTES) != 0) continue;
        if (memcmp(item->reply_id, approved->reply_id, MAIL_ID_BYTES) == 0) continue;
        emit_slot_removed(item, now_utc, MAIL_REMOVE_CLOSED_RETENTION, out);
        emitted += 1U;
    }
}

void mail_reply_emit_withdrawn_sweep(const mail_reply_slot *item, int64_t now_utc, ev_out *out) {
    if (item == NULL || item->swept != 0U) return;
    emit_slot_removed(item, now_utc, MAIL_REMOVE_CLOSED_RETENTION, out);
}

void replies_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const mail_replies_book *book = replies_read_book(view);
    mail_reply_removal_item last;
    bool has_last = false;
    (void)head;
    if (book == NULL || event == NULL || out == NULL) return;
    int64_t now_utc = (int64_t)event->at_s;
    for (uint32_t step = 0; step < MAIL_REPLIES_SWEEP_MAX; step++) {
        mail_reply_removal_item next;
        if (!mail_reply_next_removal_after(book, now_utc, has_last ? &last : NULL, &next)) return;
        emit_removed_reply_item(&next, now_utc, out);
        last = next;
        has_last = true;
    }
}
