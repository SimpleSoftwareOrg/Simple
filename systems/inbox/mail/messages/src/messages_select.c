#include <string.h>

#include "systems/inbox/mail/messages/src/messages_internal.h"

uint32_t mail_find_message_slot(const mail_messages_book *book, const uint8_t message_id[MAIL_ID_BYTES]) {
    if (book == NULL || message_id == NULL) return MAIL_NO_SLOT;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        if (book->messages[index].state == MAIL_STATE_EMPTY) continue;
        if (memcmp(book->messages[index].message_id, message_id, MAIL_ID_BYTES) == 0) return index;
    }
    return MAIL_NO_SLOT;
}

uint32_t mail_find_free_message(const mail_messages_book *book) {
    if (book == NULL) return MAIL_NO_SLOT;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        if (book->messages[index].state == MAIL_STATE_EMPTY) return index;
    }
    return MAIL_NO_SLOT;
}

static uint32_t find_oldest_by_state(const mail_messages_book *book, bool removed_only) {
    uint32_t best = MAIL_NO_SLOT;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        uint8_t state = book->messages[index].state;
        bool match = removed_only ? (state == MAIL_STATE_REMOVED)
                                  : (state == MAIL_STATE_ANSWERED || state == MAIL_STATE_DROPPED);
        if (!match) continue;
        if (best == MAIL_NO_SLOT || mail_message_older(&book->messages[index], &book->messages[best])) {
            best = index;
        }
    }
    return best;
}

uint32_t mail_find_evict_message(const mail_messages_book *book) {
    if (book == NULL) return MAIL_NO_SLOT;
    uint32_t best = find_oldest_by_state(book, true);
    if (best != MAIL_NO_SLOT) return best;
    return find_oldest_by_state(book, false);
}

uint32_t mail_find_thread_slot(const mail_messages_book *book, const uint8_t thread_id[MAIL_ID_BYTES]) {
    if (book == NULL || thread_id == NULL) return MAIL_NO_SLOT;
    for (uint32_t index = 0; index < MAIL_THREADS_CAP; index++) {
        if (book->threads[index].used == 0) continue;
        if (memcmp(book->threads[index].thread_id, thread_id, MAIL_ID_BYTES) == 0) return index;
    }
    return MAIL_NO_SLOT;
}

uint32_t mail_find_free_thread(const mail_messages_book *book) {
    if (book == NULL) return MAIL_NO_SLOT;
    for (uint32_t index = 0; index < MAIL_THREADS_CAP; index++) {
        if (book->threads[index].used == 0) return index;
    }
    return MAIL_NO_SLOT;
}

static bool thread_has_waiting(const mail_messages_book *book, const uint8_t thread_id[MAIL_ID_BYTES]) {
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        uint8_t state = book->messages[index].state;
        if (state != MAIL_STATE_NEW && state != MAIL_STATE_SEEN) continue;
        if (memcmp(book->messages[index].thread_id, thread_id, MAIL_ID_BYTES) == 0) return true;
    }
    return false;
}

static bool thread_is_empty(const mail_messages_book *book, const uint8_t thread_id[MAIL_ID_BYTES]) {
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        if (book->messages[index].state == MAIL_STATE_EMPTY) continue;
        if (memcmp(book->messages[index].thread_id, thread_id, MAIL_ID_BYTES) == 0) return false;
    }
    return true;
}

static bool thread_older(const mail_thread_slot *left, const mail_thread_slot *right) {
    if (left->last_utc != right->last_utc) return left->last_utc < right->last_utc;
    if (left->opened_utc != right->opened_utc) return left->opened_utc < right->opened_utc;
    return memcmp(left->thread_id, right->thread_id, MAIL_ID_BYTES) < 0;
}

static uint32_t find_evict_thread_mode(const mail_messages_book *book, bool empty_only) {
    uint32_t best = MAIL_NO_SLOT;
    for (uint32_t index = 0; index < MAIL_THREADS_CAP; index++) {
        if (book->threads[index].used == 0) continue;
        bool eligible = empty_only ? thread_is_empty(book, book->threads[index].thread_id)
                                   : !thread_has_waiting(book, book->threads[index].thread_id);
        if (!eligible) continue;
        if (best == MAIL_NO_SLOT || thread_older(&book->threads[index], &book->threads[best])) {
            best = index;
        }
    }
    return best;
}

uint32_t mail_find_evict_thread(const mail_messages_book *book) {
    if (book == NULL) return MAIL_NO_SLOT;
    uint32_t best = find_evict_thread_mode(book, true);
    if (best != MAIL_NO_SLOT) return best;
    return find_evict_thread_mode(book, false);
}

const mail_message_slot *mail_messages_find(const mail_messages_book *book,
                                            const uint8_t message_id[MAIL_ID_BYTES]) {
    uint32_t slot = mail_find_message_slot(book, message_id);
    if (slot == MAIL_NO_SLOT) return NULL;
    return &book->messages[slot];
}

const mail_thread_slot *mail_messages_find_thread(const mail_messages_book *book,
                                                  const uint8_t thread_id[MAIL_ID_BYTES]) {
    uint32_t slot = mail_find_thread_slot(book, thread_id);
    if (slot == MAIL_NO_SLOT) return NULL;
    return &book->threads[slot];
}

mail_waiting_counts mail_messages_waiting(const mail_messages_book *book, uint8_t channel) {
    mail_waiting_counts counts = {0};
    if (book == NULL || !mail_valid_channel(channel)) return counts;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        const mail_message_slot *slot = &book->messages[index];
        if (slot->channel != channel) continue;
        if (slot->state == MAIL_STATE_NEW) counts.new_count += 1;
        else if (slot->state == MAIL_STATE_SEEN) counts.seen_count += 1;
    }
    counts.total = counts.new_count + counts.seen_count;
    return counts;
}

static void insert_thread_sorted(const mail_message_slot **out, size_t *count, size_t cap,
                                 const mail_message_slot *item) {
    size_t pos = *count;
    if (pos == cap && !mail_message_older(item, out[cap - 1])) return;
    if (pos < cap) *count += 1;
    else pos = cap - 1;
    while (pos > 0 && mail_message_older(item, out[pos - 1])) {
        out[pos] = out[pos - 1];
        pos -= 1;
    }
    out[pos] = item;
}

size_t mail_messages_thread(const mail_messages_book *book, const uint8_t thread_id[MAIL_ID_BYTES],
                            const mail_message_slot **out, size_t cap) {
    size_t count = 0;
    if (book == NULL || thread_id == NULL || out == NULL || cap == 0) return 0;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        const mail_message_slot *slot = &book->messages[index];
        if (slot->state == MAIL_STATE_EMPTY) continue;
        if (memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) != 0) continue;
        insert_thread_sorted(out, &count, cap, slot);
    }
    return count;
}

static void insert_removal_sorted(mail_removal_item *out, size_t *count, size_t cap,
                                  const mail_removal_item *item) {
    size_t pos = *count;
    if (pos == cap && !mail_removal_older(item, &out[cap - 1])) return;
    if (pos < cap) *count += 1;
    else pos = cap - 1;
    while (pos > 0 && mail_removal_older(item, &out[pos - 1])) {
        out[pos] = out[pos - 1];
        pos -= 1;
    }
    out[pos] = *item;
}

static void consider_removal(const mail_messages_book *book, const mail_message_slot *slot,
                             int64_t now_utc, mail_removal_item *item) {
    uint8_t reason = MAIL_REMOVE_NONE;
    int64_t limit = mail_messages_deadline(book, slot, &reason);
    if (now_utc < limit) {
        item->reason = MAIL_REMOVE_NONE;
        return;
    }
    memset(item, 0, sizeof *item);
    memcpy(item->message_id, slot->message_id, MAIL_ID_BYTES);
    memcpy(item->text_hash, slot->text_hash, MAIL_HASH_BYTES);
    item->deadline_utc = limit;
    item->channel = slot->channel;
    item->reason = reason;
}

size_t mail_messages_removal_queue(const mail_messages_book *book, int64_t now_utc,
                                   mail_removal_item *out, size_t cap) {
    size_t count = 0;
    if (book == NULL || out == NULL || cap == 0) return 0;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        const mail_message_slot *slot = &book->messages[index];
        mail_removal_item item;
        if (slot->state < MAIL_STATE_NEW || slot->state > MAIL_STATE_DROPPED) continue;
        consider_removal(book, slot, now_utc, &item);
        if (item.reason == MAIL_REMOVE_NONE) continue;
        insert_removal_sorted(out, &count, cap, &item);
    }
    return count;
}

static bool hash_in_removed_ring(const mail_messages_book *book, const uint8_t hash[MAIL_HASH_BYTES]) {
    uint32_t count = book->removed_count <= MAIL_REMOVED_HASHES_CAP
                         ? book->removed_count : (uint32_t)MAIL_REMOVED_HASHES_CAP;
    for (uint32_t index = 0; index < count; index++) {
        if (memcmp(book->removed_hashes[index], hash, MAIL_HASH_BYTES) == 0) return true;
    }
    return false;
}

uint32_t mail_messages_blob_fate(const mail_messages_book *book, const uint8_t hash[MAIL_HASH_BYTES]) {
    if (book == NULL || hash == NULL || mail_all_zero(hash, MAIL_HASH_BYTES)) return MAIL_FATE_UNKNOWN;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        const mail_message_slot *slot = &book->messages[index];
        if (slot->state < MAIL_STATE_NEW || slot->state > MAIL_STATE_DROPPED) continue;
        if (memcmp(slot->text_hash, hash, MAIL_HASH_BYTES) == 0) return MAIL_FATE_PRESENT;
    }
    return hash_in_removed_ring(book, hash) ? MAIL_FATE_REMOVED : MAIL_FATE_UNKNOWN;
}

bool mail_messages_window_closes_utc(const mail_messages_book *book,
                                     const uint8_t message_id[MAIL_ID_BYTES],
                                     int64_t *out_closes_utc) {
    const mail_message_slot *slot;
    if (out_closes_utc != NULL) *out_closes_utc = 0;
    if (book == NULL || message_id == NULL) return false;
    slot = mail_messages_find(book, message_id);
    if (slot == NULL || slot->state == MAIL_STATE_REMOVED || slot->window_closes_utc <= 0) return false;
    if (out_closes_utc != NULL) *out_closes_utc = slot->window_closes_utc;
    return true;
}

uint32_t mail_messages_thread_person(const mail_messages_book *book,
                                     const uint8_t thread_id[MAIL_ID_BYTES]) {
    const mail_thread_slot *slot = mail_messages_find_thread(book, thread_id);
    if (slot == NULL) return 0U;
    return slot->person_id;
}

static bool removal_eligible(const mail_removal_item *item, const mail_removal_item *after,
                             const mail_removal_item *best, bool has_best) {
    if (item->reason == MAIL_REMOVE_NONE) return false;
    if (after != NULL && !mail_removal_older(after, item)) return false;
    return !has_best || mail_removal_older(item, best);
}

bool mail_next_removal_after(const mail_messages_book *book, int64_t now_utc,
                             const mail_removal_item *after, mail_removal_item *out_item) {
    bool found = false;
    mail_removal_item best;
    if (book == NULL || out_item == NULL) return false;
    memset(&best, 0, sizeof best);
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        const mail_message_slot *slot = &book->messages[index];
        mail_removal_item item;
        if (slot->state < MAIL_STATE_NEW || slot->state > MAIL_STATE_DROPPED) continue;
        consider_removal(book, slot, now_utc, &item);
        if (!removal_eligible(&item, after, &best, found)) continue;
        best = item;
        found = true;
    }
    if (found) *out_item = best;
    return found;
}
