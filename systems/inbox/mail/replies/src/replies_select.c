#include <string.h>

#include "systems/inbox/mail/replies/src/replies_internal.h"

void mail_reply_bump_counter(uint32_t *counter) {
    if (*counter < UINT32_MAX) *counter += 1;
}

void mail_reply_recount(mail_replies_book *book) {
    uint32_t total = 0;
    uint32_t open = 0;
    uint32_t threads = 0;
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        uint8_t state = book->replies[index].state;
        if (state == MAIL_REPLY_STATE_EMPTY) continue;
        total += 1;
        if (mail_reply_is_open_state(state)) open += 1;
    }
    for (uint32_t index = 0; index < MAIL_REPLIES_THREADS_CAP; index++) {
        if (book->threads[index].used != 0) threads += 1;
    }
    book->reply_count = total;
    book->open_count = open;
    book->thread_count = threads;
}

uint32_t mail_reply_find_slot(const mail_replies_book *book, const uint8_t reply_id[MAIL_ID_BYTES]) {
    if (book == NULL || reply_id == NULL) return MAIL_REPLY_NO_SLOT;
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        if (book->replies[index].state == MAIL_REPLY_STATE_EMPTY) continue;
        if (memcmp(book->replies[index].reply_id, reply_id, MAIL_ID_BYTES) == 0) return index;
    }
    return MAIL_REPLY_NO_SLOT;
}

uint32_t mail_reply_find_free_slot(const mail_replies_book *book) {
    if (book == NULL) return MAIL_REPLY_NO_SLOT;
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        if (book->replies[index].state == MAIL_REPLY_STATE_EMPTY) return index;
    }
    return MAIL_REPLY_NO_SLOT;
}

static uint32_t find_evict_reply_mode(const mail_replies_book *book, bool swept_only) {
    uint32_t best = MAIL_REPLY_NO_SLOT;
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        const mail_reply_slot *slot = &book->replies[index];
        bool match = swept_only ? (slot->state != MAIL_REPLY_STATE_EMPTY && slot->swept != 0U)
                                : mail_reply_is_closed_state(slot->state);
        if (!match) continue;
        if (best == MAIL_REPLY_NO_SLOT || mail_reply_closed_older(slot, &book->replies[best])) {
            best = index;
        }
    }
    return best;
}

uint32_t mail_reply_find_evict_slot(const mail_replies_book *book) {
    if (book == NULL) return MAIL_REPLY_NO_SLOT;
    uint32_t best = find_evict_reply_mode(book, false);
    if (best != MAIL_REPLY_NO_SLOT) return best;
    return find_evict_reply_mode(book, true);
}

uint32_t mail_reply_find_thread_slot(const mail_replies_book *book, const uint8_t thread_id[MAIL_ID_BYTES]) {
    if (book == NULL || thread_id == NULL) return MAIL_REPLY_NO_SLOT;
    for (uint32_t index = 0; index < MAIL_REPLIES_THREADS_CAP; index++) {
        if (book->threads[index].used == 0) continue;
        if (memcmp(book->threads[index].thread_id, thread_id, MAIL_ID_BYTES) == 0) return index;
    }
    return MAIL_REPLY_NO_SLOT;
}

uint32_t mail_reply_find_free_thread(const mail_replies_book *book) {
    if (book == NULL) return MAIL_REPLY_NO_SLOT;
    for (uint32_t index = 0; index < MAIL_REPLIES_THREADS_CAP; index++) {
        if (book->threads[index].used == 0) return index;
    }
    return MAIL_REPLY_NO_SLOT;
}

static bool thread_has_open_reply(const mail_replies_book *book, const uint8_t thread_id[MAIL_ID_BYTES]) {
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        if (!mail_reply_is_open_state(book->replies[index].state)) continue;
        if (memcmp(book->replies[index].thread_id, thread_id, MAIL_ID_BYTES) == 0) return true;
    }
    return false;
}

uint32_t mail_reply_find_evict_thread(const mail_replies_book *book) {
    uint32_t best = MAIL_REPLY_NO_SLOT;
    if (book == NULL) return MAIL_REPLY_NO_SLOT;
    for (uint32_t index = 0; index < MAIL_REPLIES_THREADS_CAP; index++) {
        if (book->threads[index].used == 0) continue;
        if (thread_has_open_reply(book, book->threads[index].thread_id)) continue;
        if (best == MAIL_REPLY_NO_SLOT || mail_reply_thread_older(&book->threads[index], &book->threads[best])) {
            best = index;
        }
    }
    return best;
}

static bool recent_older(const mail_reply_inbound_ref *left, const mail_reply_inbound_ref *right) {
    if (left->received_utc != right->received_utc) return left->received_utc < right->received_utc;
    return memcmp(left->message_id, right->message_id, MAIL_ID_BYTES) < 0;
}

static void insert_recent(mail_reply_thread_slot *thread, const mail_reply_inbound_ref *entry) {
    uint8_t count = thread->recent_count <= MAIL_REPLIES_MARK_BATCH ? thread->recent_count : MAIL_REPLIES_MARK_BATCH;
    uint8_t pos = count;
    if (count == MAIL_REPLIES_MARK_BATCH) {
        if (!recent_older(&thread->recent[0], entry)) return;
        memmove(&thread->recent[0], &thread->recent[1],
                (size_t)(MAIL_REPLIES_MARK_BATCH - 1U) * sizeof thread->recent[0]);
        pos = MAIL_REPLIES_MARK_BATCH - 1U;
    } else {
        thread->recent_count = count;
        thread->recent_count += 1U;
    }
    while (pos > 0 && recent_older(entry, &thread->recent[pos - 1U])) {
        thread->recent[pos] = thread->recent[pos - 1U];
        pos -= 1U;
    }
    thread->recent[pos] = *entry;
}

void mail_reply_record_recent(mail_reply_thread_slot *thread, const uint8_t message_id[MAIL_ID_BYTES],
                              const uint8_t ext_id_hash[MAIL_HASH_BYTES], int64_t received_utc) {
    mail_reply_inbound_ref entry;
    uint32_t count = thread->recent_count <= MAIL_REPLIES_MARK_BATCH ? thread->recent_count : MAIL_REPLIES_MARK_BATCH;
    for (uint32_t index = 0; index < count; index++) {
        if (memcmp(thread->recent[index].message_id, message_id, MAIL_ID_BYTES) == 0) return;
    }
    memset(&entry, 0, sizeof entry);
    memcpy(entry.message_id, message_id, MAIL_ID_BYTES);
    if (ext_id_hash != NULL) memcpy(entry.ext_id_hash, ext_id_hash, MAIL_HASH_BYTES);
    entry.received_utc = received_utc;
    insert_recent(thread, &entry);
}

static void remove_recent_from_thread(mail_reply_thread_slot *thread, const uint8_t message_id[MAIL_ID_BYTES]) {
    uint8_t count = thread->recent_count <= MAIL_REPLIES_MARK_BATCH ? thread->recent_count : MAIL_REPLIES_MARK_BATCH;
    for (uint8_t index = 0; index < count; index++) {
        if (memcmp(thread->recent[index].message_id, message_id, MAIL_ID_BYTES) != 0) continue;
        if (index + 1U < count) {
            memmove(&thread->recent[index], &thread->recent[index + 1U],
                    (size_t)(count - index - 1U) * sizeof thread->recent[0]);
        }
        memset(&thread->recent[count - 1U], 0, sizeof thread->recent[0]);
        thread->recent_count = count;
        thread->recent_count -= 1U;
        return;
    }
}

void mail_reply_remove_recent(mail_replies_book *book, const uint8_t message_id[MAIL_ID_BYTES]) {
    for (uint32_t index = 0; index < MAIL_REPLIES_THREADS_CAP; index++) {
        if (book->threads[index].used == 0) continue;
        remove_recent_from_thread(&book->threads[index], message_id);
    }
}

uint32_t mail_replies_window_s(const mail_replies_book *book, uint8_t channel) {
    if (book == NULL || !mail_reply_valid_channel(channel)) return MAIL_REPLIES_WINDOW_DEFAULT_S;
    const mail_reply_window_slot *slot = &book->windows[channel - 1U];
    if (slot->configured == 0) return MAIL_REPLIES_WINDOW_DEFAULT_S;
    if (slot->window_s > MAIL_ANSWER_WINDOW_MAX_S) return MAIL_ANSWER_WINDOW_MAX_S;
    return slot->window_s;
}

static bool pick_effective_close(int64_t record_close, int64_t channel_close, int64_t *out_closes_utc) {
    int64_t closes = 0;
    if (record_close <= 0 && channel_close <= 0) return false;
    if (record_close > 0) closes = record_close;
    if (channel_close > 0 && (closes == 0 || channel_close < closes)) closes = channel_close;
    if (out_closes_utc != NULL) *out_closes_utc = closes;
    return true;
}

bool mail_replies_window_closes_utc(const mail_replies_book *book, const mail_reply_thread_slot *thread,
                                    int64_t *out_closes_utc) {
    uint32_t window_s;
    int64_t record_close = 0;
    int64_t channel_close = 0;
    if (book == NULL || thread == NULL || thread->has_inbound == 0) return false;
    if (thread->has_record_close != 0 && thread->record_closes_utc > 0) {
        record_close = thread->record_closes_utc;
    }
    window_s = mail_replies_window_s(book, thread->channel);
    if (window_s > 0) channel_close = mail_reply_add_window_sat(thread->last_inbound_utc, window_s);
    return pick_effective_close(record_close, channel_close, out_closes_utc);
}

const mail_reply_slot *mail_replies_find(const mail_replies_book *book, const uint8_t reply_id[MAIL_ID_BYTES]) {
    uint32_t slot = mail_reply_find_slot(book, reply_id);
    if (slot == MAIL_REPLY_NO_SLOT) return NULL;
    return &book->replies[slot];
}

const mail_reply_thread_slot *mail_replies_find_thread(const mail_replies_book *book,
                                                       const uint8_t thread_id[MAIL_ID_BYTES]) {
    uint32_t slot = mail_reply_find_thread_slot(book, thread_id);
    if (slot == MAIL_REPLY_NO_SLOT) return NULL;
    return &book->threads[slot];
}

const mail_reply_slot *mail_replies_in_flight(const mail_replies_book *book,
                                              const uint8_t thread_id[MAIL_ID_BYTES]) {
    if (book == NULL || thread_id == NULL) return NULL;
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        const mail_reply_slot *slot = &book->replies[index];
        if (slot->state != MAIL_REPLY_STATE_READY) continue;
        if (memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) == 0) return slot;
    }
    return NULL;
}

static void insert_reply_sorted(const mail_reply_slot **out, size_t *count, size_t cap,
                                const mail_reply_slot *item) {
    size_t pos = *count;
    if (pos == cap && !mail_reply_older(item, out[cap - 1U])) return;
    if (pos < cap) *count += 1U;
    else pos = cap - 1U;
    while (pos > 0 && mail_reply_older(item, out[pos - 1U])) {
        out[pos] = out[pos - 1U];
        pos -= 1U;
    }
    out[pos] = item;
}

size_t mail_replies_waiting_approval(const mail_replies_book *book, const mail_reply_slot **out, size_t cap) {
    size_t count = 0;
    if (book == NULL || out == NULL || cap == 0) return 0;
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        const mail_reply_slot *slot = &book->replies[index];
        if (slot->state != MAIL_REPLY_STATE_DRAFTED) continue;
        insert_reply_sorted(out, &count, cap, slot);
    }
    return count;
}

size_t mail_replies_for_thread(const mail_replies_book *book, const uint8_t thread_id[MAIL_ID_BYTES],
                               const mail_reply_slot **out, size_t cap) {
    size_t count = 0;
    if (book == NULL || thread_id == NULL || out == NULL || cap == 0) return 0;
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        const mail_reply_slot *slot = &book->replies[index];
        if (slot->state == MAIL_REPLY_STATE_EMPTY) continue;
        if (memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) != 0) continue;
        insert_reply_sorted(out, &count, cap, slot);
    }
    return count;
}

static void insert_reply_removal_sorted(mail_reply_removal_item *out, size_t *count, size_t cap,
                                        const mail_reply_removal_item *item) {
    size_t pos = *count;
    if (pos == cap && !mail_reply_removal_older(item, &out[cap - 1U])) return;
    if (pos < cap) *count += 1U;
    else pos = cap - 1U;
    while (pos > 0 && mail_reply_removal_older(item, &out[pos - 1U])) {
        out[pos] = out[pos - 1U];
        pos -= 1U;
    }
    out[pos] = *item;
}

static bool consider_reply_removal(const mail_replies_book *book, const mail_reply_slot *slot,
                                   int64_t now_utc, mail_reply_removal_item *item) {
    uint8_t reason = MAIL_REMOVE_NONE;
    int64_t limit = mail_replies_deadline(book, slot, &reason);
    if (now_utc < limit) return false;
    memset(item, 0, sizeof *item);
    memcpy(item->reply_id, slot->reply_id, MAIL_ID_BYTES);
    memcpy(item->text_hash, slot->text_hash, MAIL_HASH_BYTES);
    item->deadline_utc = limit;
    item->channel = slot->channel;
    item->reason = reason;
    return true;
}

size_t mail_replies_removal_queue(const mail_replies_book *book, int64_t now_utc,
                                  mail_reply_removal_item *out, size_t cap) {
    size_t count = 0;
    if (book == NULL || out == NULL || cap == 0) return 0;
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        const mail_reply_slot *slot = &book->replies[index];
        mail_reply_removal_item item;
        if (slot->state == MAIL_REPLY_STATE_EMPTY || slot->swept != 0U) continue;
        if (!consider_reply_removal(book, slot, now_utc, &item)) continue;
        insert_reply_removal_sorted(out, &count, cap, &item);
    }
    return count;
}

static bool reply_removal_eligible(const mail_reply_removal_item *item,
                                   const mail_reply_removal_item *after,
                                   const mail_reply_removal_item *best, bool has_best) {
    if (after != NULL && !mail_reply_removal_older(after, item)) return false;
    return !has_best || mail_reply_removal_older(item, best);
}

bool mail_reply_next_removal_after(const mail_replies_book *book, int64_t now_utc,
                                   const mail_reply_removal_item *after,
                                   mail_reply_removal_item *out_item) {
    bool found = false;
    mail_reply_removal_item best;
    if (book == NULL || out_item == NULL) return false;
    memset(&best, 0, sizeof best);
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        const mail_reply_slot *slot = &book->replies[index];
        mail_reply_removal_item item;
        if (slot->state == MAIL_REPLY_STATE_EMPTY || slot->swept != 0U) continue;
        if (!consider_reply_removal(book, slot, now_utc, &item)) continue;
        if (!reply_removal_eligible(&item, after, &best, found)) continue;
        best = item;
        found = true;
    }
    if (found) *out_item = best;
    return found;
}

static bool reply_hash_in_removed_ring(const mail_replies_book *book, const uint8_t hash[MAIL_HASH_BYTES]) {
    uint32_t count = book->removed_count <= MAIL_REPLIES_REMOVED_HASHES_CAP
                         ? book->removed_count : (uint32_t)MAIL_REPLIES_REMOVED_HASHES_CAP;
    for (uint32_t index = 0; index < count; index++) {
        if (memcmp(book->removed_hashes[index], hash, MAIL_HASH_BYTES) == 0) return true;
    }
    return false;
}

uint32_t mail_replies_blob_fate(const mail_replies_book *book, const uint8_t hash[MAIL_HASH_BYTES]) {
    if (book == NULL || hash == NULL || mail_reply_all_zero(hash, MAIL_HASH_BYTES)) return MAIL_REPLIES_FATE_UNKNOWN;
    for (uint32_t index = 0; index < MAIL_REPLIES_CAP; index++) {
        const mail_reply_slot *slot = &book->replies[index];
        if (slot->state == MAIL_REPLY_STATE_EMPTY || slot->swept != 0U) continue;
        if (memcmp(slot->text_hash, hash, MAIL_HASH_BYTES) == 0) return MAIL_REPLIES_FATE_PRESENT;
        if (memcmp(slot->approved_hash, hash, MAIL_HASH_BYTES) == 0) return MAIL_REPLIES_FATE_PRESENT;
    }
    return reply_hash_in_removed_ring(book, hash) ? MAIL_REPLIES_FATE_REMOVED : MAIL_REPLIES_FATE_UNKNOWN;
}
