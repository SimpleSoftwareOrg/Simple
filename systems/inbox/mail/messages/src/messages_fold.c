#include <string.h>

#include "systems/inbox/mail/messages/src/messages_internal.h"

static void recount_book(mail_messages_book *book) {
    uint32_t msgs = 0;
    uint32_t threads = 0;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        if (book->messages[index].state != MAIL_STATE_EMPTY) msgs += 1;
    }
    for (uint32_t index = 0; index < MAIL_THREADS_CAP; index++) {
        if (book->threads[index].used != 0) threads += 1;
    }
    book->message_count = msgs;
    book->thread_count = threads;
}

static void bump_counter(uint32_t *counter) {
    if (*counter < UINT32_MAX) *counter += 1;
}

static void clear_thread_messages(mail_messages_book *book, const uint8_t thread_id[MAIL_ID_BYTES]) {
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        mail_message_slot *slot = &book->messages[index];
        if (slot->state == MAIL_STATE_EMPTY) continue;
        if (memcmp(slot->thread_id, thread_id, MAIL_ID_BYTES) != 0) continue;
        memset(slot, 0, sizeof *slot);
        bump_counter(&book->evicted_count);
    }
}

static void touch_thread(mail_messages_book *book, const uint8_t thread_id[MAIL_ID_BYTES], int64_t when_utc) {
    uint32_t slot = mail_find_thread_slot(book, thread_id);
    if (slot == MAIL_NO_SLOT) return;
    if (when_utc > book->threads[slot].last_utc) book->threads[slot].last_utc = when_utc;
}

static void write_thread_slot(mail_thread_slot *slot, const mail_thread_opened *event) {
    memset(slot, 0, sizeof *slot);
    memcpy(slot->thread_id, event->thread_id, MAIL_ID_BYTES);
    slot->opened_utc = event->opened_utc;
    slot->last_utc = event->opened_utc;
    slot->channel = event->channel;
    slot->used = 1;
}

void messages_book_on_thread_opened(void *state, const ev_head *head, const mail_thread_opened *event) {
    messages_state *holder = state;
    mail_messages_book *book = &holder->book;
    (void)head;
    if (!mail_valid_channel(event->channel) || mail_all_zero(event->thread_id, MAIL_ID_BYTES)) return;
    if (mail_find_thread_slot(book, event->thread_id) != MAIL_NO_SLOT) return;
    uint32_t slot = mail_find_free_thread(book);
    if (slot == MAIL_NO_SLOT) {
        slot = mail_find_evict_thread(book);
        if (slot == MAIL_NO_SLOT) return;
        clear_thread_messages(book, book->threads[slot].thread_id);
        bump_counter(&book->evicted_count);
    }
    write_thread_slot(&book->threads[slot], event);
    recount_book(book);
}

static void fill_message_slot(mail_message_slot *slot, const mail_message_received *event) {
    memset(slot, 0, sizeof *slot);
    memcpy(slot->message_id, event->message_id, MAIL_ID_BYTES);
    memcpy(slot->thread_id, event->thread_id, MAIL_ID_BYTES);
    memcpy(slot->text_hash, event->text_hash, MAIL_HASH_BYTES);
    memcpy(slot->sender_hash, event->sender_hash, MAIL_HASH_BYTES);
    slot->received_utc = event->received_utc;
    slot->text_bytes = event->text_bytes;
    slot->channel = event->channel;
    slot->state = MAIL_STATE_NEW;
}

static void record_removed_hash(mail_messages_book *book, const uint8_t hash[MAIL_HASH_BYTES]) {
    uint32_t count = book->removed_count <= MAIL_REMOVED_HASHES_CAP
                         ? book->removed_count : (uint32_t)MAIL_REMOVED_HASHES_CAP;
    uint32_t slot = book->removed_next < MAIL_REMOVED_HASHES_CAP ? book->removed_next : 0U;
    if (mail_all_zero(hash, MAIL_HASH_BYTES)) return;
    for (uint32_t index = 0; index < count; index++) {
        if (memcmp(book->removed_hashes[index], hash, MAIL_HASH_BYTES) == 0) return;
    }
    memcpy(book->removed_hashes[slot], hash, MAIL_HASH_BYTES);
    book->removed_next = (slot + 1U) % (uint32_t)MAIL_REMOVED_HASHES_CAP;
    book->removed_count = count < MAIL_REMOVED_HASHES_CAP ? count + 1U : (uint32_t)MAIL_REMOVED_HASHES_CAP;
}

static void apply_pending_ext(mail_messages_book *book, mail_message_slot *slot,
                              const mail_message_received *event) {
    const mail_pending_ext *pending = &book->pending_ext;
    if (pending->used != 0 && pending->channel == event->channel &&
        memcmp(pending->message_id, event->message_id, MAIL_ID_BYTES) == 0) {
        memcpy(slot->ext_id_hash, pending->ext_id_hash, MAIL_HASH_BYTES);
    }
    memset(&book->pending_ext, 0, sizeof book->pending_ext);
}

void messages_book_on_message_received(void *state, const ev_head *head, const mail_message_received *event) {
    messages_state *holder = state;
    mail_messages_book *book = &holder->book;
    (void)head;
    if (!mail_valid_channel(event->channel) || mail_all_zero(event->message_id, MAIL_ID_BYTES)) return;
    if (event->text_bytes > MAIL_TEXT_BYTES_MAX) return;
    if (mail_find_message_slot(book, event->message_id) != MAIL_NO_SLOT) return;
    uint32_t slot = mail_find_free_message(book);
    if (slot == MAIL_NO_SLOT) {
        slot = mail_find_evict_message(book);
        if (slot == MAIL_NO_SLOT) return;
        bump_counter(&book->evicted_count);
    }
    fill_message_slot(&book->messages[slot], event);
    apply_pending_ext(book, &book->messages[slot], event);
    touch_thread(book, event->thread_id, event->received_utc);
    recount_book(book);
}

static void fold_state_move(mail_messages_book *book, const mail_state_changed *event, uint8_t target) {
    if (!mail_valid_channel(event->channel) || event->person == 0) return;
    uint32_t slot = mail_find_message_slot(book, event->message_id);
    if (slot == MAIL_NO_SLOT) return;
    mail_message_slot *item = &book->messages[slot];
    if (!mail_messages_can_move(item->state, target)) return;
    item->state = target;
    item->person = event->person;
    if (target == MAIL_STATE_ANSWERED || target == MAIL_STATE_DROPPED) item->closed_utc = event->changed_utc;
    touch_thread(book, item->thread_id, event->changed_utc);
}

void messages_book_on_message_seen(void *state, const ev_head *head, const mail_state_changed *event) {
    messages_state *holder = state;
    (void)head;
    fold_state_move(&holder->book, event, MAIL_STATE_SEEN);
}

void messages_book_on_message_answered(void *state, const ev_head *head, const mail_state_changed *event) {
    messages_state *holder = state;
    (void)head;
    fold_state_move(&holder->book, event, MAIL_STATE_ANSWERED);
}

void messages_book_on_message_dropped(void *state, const ev_head *head, const mail_state_changed *event) {
    messages_state *holder = state;
    (void)head;
    fold_state_move(&holder->book, event, MAIL_STATE_DROPPED);
}

void messages_book_on_message_removed(void *state, const ev_head *head, const mail_message_removed *event) {
    messages_state *holder = state;
    mail_messages_book *book = &holder->book;
    (void)head;
    if (!mail_valid_channel(event->channel)) return;
    if (event->reason < MAIL_REMOVE_OPEN_RETENTION || event->reason > MAIL_REMOVE_CLOSED_RETENTION) return;
    uint32_t slot = mail_find_message_slot(book, event->message_id);
    if (slot == MAIL_NO_SLOT) return;
    mail_message_slot *item = &book->messages[slot];
    if (!mail_messages_can_move(item->state, MAIL_STATE_REMOVED)) return;
    record_removed_hash(book, item->text_hash);
    item->state = MAIL_STATE_REMOVED;
    item->removed_utc = event->removed_utc;
    item->remove_reason = event->reason;
    item->text_bytes = 0;
    memset(item->text_hash, 0, MAIL_HASH_BYTES);
    memset(item->sender_hash, 0, MAIL_HASH_BYTES);
}

void messages_book_on_retention_set(void *state, const ev_head *head, const mail_retention_set *event) {
    messages_state *holder = state;
    mail_messages_book *book = &holder->book;
    (void)head;
    if (!mail_valid_channel(event->channel)) return;
    if (!mail_valid_retention(event->open_days) || !mail_valid_retention(event->closed_days)) return;
    mail_retention_slot *slot = &book->retention[event->channel - 1];
    slot->open_days = event->open_days;
    slot->closed_days = event->closed_days;
    slot->configured = 1;
    memset(slot->reserved, 0, sizeof slot->reserved);
}

void messages_book_on_rejected(void *state, const ev_head *head, const mail_rejected *event) {
    messages_state *holder = state;
    (void)head;
    (void)event;
    bump_counter(&holder->book.rejected_count);
}

static bool valid_receive_for_ext(const mail_receive_message *event) {
    if (!mail_all_zero(event->reserved, sizeof event->reserved)) return false;
    if (event->text_bytes > MAIL_TEXT_BYTES_MAX || !mail_valid_channel(event->channel)) return false;
    if (mail_all_zero(event->ext_id_hash, MAIL_HASH_BYTES)) return false;
    if (mail_all_zero(event->thread_key_hash, MAIL_HASH_BYTES)) return false;
    return !mail_all_zero(event->text_hash, MAIL_HASH_BYTES) && !mail_all_zero(event->sender_hash, MAIL_HASH_BYTES);
}

void messages_book_on_receive_message(void *state, const ev_head *head, const mail_receive_message *event) {
    messages_state *holder = state;
    mail_pending_ext *pending = &holder->book.pending_ext;
    (void)head;
    memset(pending, 0, sizeof *pending);
    if (!valid_receive_for_ext(event)) return;
    if (!mail_messages_derive_id(event->channel, event->ext_id_hash, event->thread_key_hash, pending->message_id)) {
        return;
    }
    if (!mail_messages_derive_thread_id(event->channel, event->thread_key_hash, pending->thread_id)) {
        memset(pending, 0, sizeof *pending);
        return;
    }
    memcpy(pending->ext_id_hash, event->ext_id_hash, MAIL_HASH_BYTES);
    pending->channel = event->channel;
    pending->used = 1;
}

void messages_book_on_receive_window(void *state, const ev_head *head, const mail_receive_window *event) {
    messages_state *holder = state;
    mail_messages_book *book = &holder->book;
    (void)head;
    if (!mail_valid_channel(event->channel) || event->window_closes_utc <= 0) return;
    if (mail_all_zero(event->ext_id_hash, MAIL_HASH_BYTES)) return;
    if (!mail_all_zero(event->reserved, sizeof event->reserved)) return;
    for (uint32_t index = 0; index < MAIL_MESSAGES_CAP; index++) {
        mail_message_slot *slot = &book->messages[index];
        if (slot->state == MAIL_STATE_EMPTY || slot->channel != event->channel) continue;
        if (memcmp(slot->ext_id_hash, event->ext_id_hash, MAIL_HASH_BYTES) != 0) continue;
        slot->window_closes_utc = event->window_closes_utc;
        return;
    }
}

void messages_book_on_thread_linked(void *state, const ev_head *head, const mail_thread_linked *event) {
    messages_state *holder = state;
    uint32_t slot;
    (void)head;
    if (event->person_id == 0U || event->linked_by == 0U || event->linked_utc < 0) return;
    if (mail_all_zero(event->thread_id, MAIL_ID_BYTES)) return;
    slot = mail_find_thread_slot(&holder->book, event->thread_id);
    if (slot == MAIL_NO_SLOT || holder->book.threads[slot].person_id != 0U) return;
    holder->book.threads[slot].person_id = event->person_id;
}

void messages_book_on_thread_unlinked(void *state, const ev_head *head, const mail_thread_unlinked *event) {
    messages_state *holder = state;
    uint32_t slot;
    (void)head;
    if (event->person_id == 0U || event->unlinked_by == 0U || event->unlinked_utc < 0) return;
    if (mail_all_zero(event->thread_id, MAIL_ID_BYTES)) return;
    slot = mail_find_thread_slot(&holder->book, event->thread_id);
    if (slot == MAIL_NO_SLOT || holder->book.threads[slot].person_id != event->person_id) return;
    holder->book.threads[slot].person_id = 0U;
}

void messages_book_on_thread_erased(void *state, const ev_head *head, const mail_thread_erased *event) {
    messages_state *holder = state;
    uint32_t slot;
    (void)head;
    if (event->person == 0U || event->erased_utc < 0) return;
    if (mail_all_zero(event->thread_id, MAIL_ID_BYTES)) return;
    if (!mail_all_zero(event->reserved, sizeof event->reserved)) return;
    slot = mail_find_thread_slot(&holder->book, event->thread_id);
    if (slot == MAIL_NO_SLOT) return;
    holder->book.threads[slot].person_id = 0U;
}

void messages_book_on_people_removed(void *state, const ev_head *head, const people_removed *event) {
    messages_state *holder = state;
    mail_messages_book *book = &holder->book;
    (void)head;
    if (event->person == 0U) return;
    for (uint32_t index = 0; index < MAIL_THREADS_CAP; index++) {
        mail_thread_slot *slot = &book->threads[index];
        if (slot->used == 0U || slot->person_id != event->person) continue;
        slot->person_id = 0U;
    }
}
