#include <string.h>

#include "systems/inbox/mail/mail_actor/src/mail_actor_internal.h"

static bool mail_actor_valid_recipient_event(const mail_recipient_blob *event) {
    if (!mail_actor_valid_channel(event->channel)) return false;
    if (event->blob_bytes == 0U || event->blob_bytes > MAIL_RECIPIENT_BLOB_LONG_MAX_BYTES) return false;
    if (!mail_actor_all_zero(event->reserved, sizeof event->reserved)) return false;
    if (mail_actor_all_zero(event->thread_key_hash, MAIL_HASH_BYTES)) return false;
    if (mail_actor_all_zero(event->recipient_mark_hash, MAIL_HASH_BYTES)) return false;
    return !mail_actor_all_zero(event->blob_hash, MAIL_HASH_BYTES);
}

static void mail_actor_clear_flight(mail_actor_book *book, const uint8_t reply_id[MAIL_ID_BYTES]) {
    uint32_t slot = mail_actor_flight_slot(book, reply_id);
    if (slot == MAIL_ACTOR_NO_SLOT) return;
    memset(&book->flights[slot], 0, sizeof book->flights[slot]);
    mail_actor_recount(book);
}

static void mail_actor_store_recipient(mail_actor_book *book, const uint8_t thread_id[MAIL_ID_BYTES],
                                       const mail_recipient_blob *event) {
    uint32_t slot = mail_actor_free_recipient(book);
    if (slot == MAIL_ACTOR_NO_SLOT) return;
    memset(&book->recipients[slot], 0, sizeof book->recipients[slot]);
    memcpy(book->recipients[slot].thread_id, thread_id, MAIL_ID_BYTES);
    memcpy(book->recipients[slot].recipient_mark_hash, event->recipient_mark_hash, MAIL_HASH_BYTES);
    memcpy(book->recipients[slot].blob_hash, event->blob_hash, MAIL_HASH_BYTES);
    book->recipients[slot].blob_bytes = event->blob_bytes;
    book->recipients[slot].channel = event->channel;
    book->recipients[slot].used = 1U;
    mail_actor_recount(book);
}

void mail_actor_book_on_recipient_blob(void *state, const ev_head *head, const mail_recipient_blob *event) {
    mail_actor_state *holder = state;
    uint8_t thread_id[MAIL_ID_BYTES];
    (void)head;
    if (!mail_actor_valid_recipient_event(event)) return;
    if (!mail_messages_derive_thread_id(event->channel, event->thread_key_hash, thread_id)) return;
    if (mail_actor_recipient_slot(&holder->book, thread_id) != MAIL_ACTOR_NO_SLOT) return;
    mail_actor_store_recipient(&holder->book, thread_id, event);
}

static bool mail_actor_valid_send_wanted(const mail_send_wanted *event) {
    if (!mail_actor_valid_channel(event->channel) || event->send_seq == 0U) return false;
    if (!mail_actor_all_zero(event->reserved, sizeof event->reserved)) return false;
    if (mail_actor_all_zero(event->reply_id, MAIL_ID_BYTES)) return false;
    return !mail_actor_all_zero(event->thread_id, MAIL_ID_BYTES);
}

static void mail_actor_store_flight(mail_actor_book *book, const mail_send_wanted *event) {
    uint32_t slot = mail_actor_free_flight(book);
    if (slot == MAIL_ACTOR_NO_SLOT) return;
    memset(&book->flights[slot], 0, sizeof book->flights[slot]);
    memcpy(book->flights[slot].reply_id, event->reply_id, MAIL_ID_BYTES);
    memcpy(book->flights[slot].thread_id, event->thread_id, MAIL_ID_BYTES);
    book->flights[slot].send_seq = event->send_seq;
    book->flights[slot].channel = event->channel;
    book->flights[slot].used = 1U;
    mail_actor_recount(book);
}

void mail_actor_book_on_send_wanted(void *state, const ev_head *head, const mail_send_wanted *event) {
    mail_actor_state *holder = state;
    (void)head;
    if (!mail_actor_valid_send_wanted(event)) return;
    if (event->send_seq > holder->book.next_seq) holder->book.next_seq = event->send_seq;
    if (mail_actor_flight_slot(&holder->book, event->reply_id) != MAIL_ACTOR_NO_SLOT) return;
    if (mail_actor_flight_for_thread(&holder->book, event->thread_id) != NULL) return;
    mail_actor_store_flight(&holder->book, event);
}

void mail_actor_book_on_send_ended(void *state, const ev_head *head, const mail_send_ended *event) {
    mail_actor_state *holder = state;
    (void)head;
    if (event == NULL || !mail_actor_all_zero(event->reserved, sizeof event->reserved)) return;
    mail_actor_clear_flight(&holder->book, event->reply_id);
}

void mail_actor_book_on_send_cancel(void *state, const ev_head *head, const mail_send_cancel *event) {
    mail_actor_state *holder = state;
    (void)head;
    if (event == NULL || !mail_actor_all_zero(event->reserved, sizeof event->reserved)) return;
    mail_actor_clear_flight(&holder->book, event->reply_id);
    mail_actor_bump(&holder->book.cancelled_count);
}

void mail_actor_book_on_reply_sent(void *state, const ev_head *head, const mail_reply_sent *event) {
    mail_actor_state *holder = state;
    (void)head;
    if (event == NULL) return;
    mail_actor_clear_flight(&holder->book, event->reply_id);
    mail_actor_bump(&holder->book.sent_count);
}

void mail_actor_book_on_reply_failed(void *state, const ev_head *head, const mail_reply_failed *event) {
    mail_actor_state *holder = state;
    (void)head;
    if (event == NULL) return;
    mail_actor_clear_flight(&holder->book, event->reply_id);
    mail_actor_bump(&holder->book.failed_count);
}

void mail_actor_book_on_reply_unknown(void *state, const ev_head *head, const mail_reply_unknown *event) {
    mail_actor_state *holder = state;
    (void)head;
    if (event == NULL) return;
    mail_actor_clear_flight(&holder->book, event->reply_id);
    mail_actor_bump(&holder->book.unknown_count);
}

void mail_actor_book_on_reply_resolved(void *state, const ev_head *head, const mail_reply_resolved *event) {
    mail_actor_state *holder = state;
    (void)head;
    if (event == NULL) return;
    mail_actor_clear_flight(&holder->book, event->reply_id);
}

void mail_actor_book_on_reply_withdrawn(void *state, const ev_head *head, const mail_reply_withdrawn *event) {
    mail_actor_state *holder = state;
    (void)head;
    if (event == NULL) return;
    mail_actor_clear_flight(&holder->book, event->reply_id);
}

void mail_actor_book_on_send_refused(void *state, const ev_head *head, const mail_send_refused *event) {
    mail_actor_state *holder = state;
    (void)head;
    (void)event;
    mail_actor_bump(&holder->book.refused_count);
}

void mail_actor_book_on_reply_unsupported(void *state, const ev_head *head,
                                          const mail_reply_unsupported *event) {
    mail_actor_state *holder = state;
    (void)head;
    (void)event;
    mail_actor_bump(&holder->book.unsupported_count);
}

void mail_actor_book_on_thread_erased(void *state, const ev_head *head, const mail_thread_erased *event) {
    mail_actor_state *holder = state;
    mail_actor_book *book = &holder->book;
    uint32_t rec_slot;
    (void)head;
    if (event == NULL || mail_actor_all_zero(event->thread_id, MAIL_ID_BYTES)) return;
    rec_slot = mail_actor_recipient_slot(book, event->thread_id);
    if (rec_slot != MAIL_ACTOR_NO_SLOT) memset(&book->recipients[rec_slot], 0, sizeof book->recipients[rec_slot]);
    for (uint32_t index = 0; index < MAIL_ACTOR_IN_FLIGHT_CAP; index++) {
        if (book->flights[index].used == 0U) continue;
        if (memcmp(book->flights[index].thread_id, event->thread_id, MAIL_ID_BYTES) != 0) continue;
        memset(&book->flights[index], 0, sizeof book->flights[index]);
    }
    mail_actor_recount(book);
}

static bool mail_actor_valid_send_wanted_page(const mail_send_wanted_page *event) {
    if (event == NULL || event->send_seq == 0U) return false;
    if (event->channel != MAIL_ACTOR_CHANNEL_PAGE_MESSAGE &&
        event->channel != MAIL_ACTOR_CHANNEL_INSTAGRAM_MESSAGE) return false;
    if (!mail_actor_all_zero(event->reserved, sizeof event->reserved)) return false;
    if (event->window_closes_utc < 0) return false;
    if (mail_actor_all_zero(event->reply_id, MAIL_ID_BYTES)) return false;
    return !mail_actor_all_zero(event->thread_id, MAIL_ID_BYTES);
}

static void mail_actor_fill_flight_page(mail_actor_flight *flight, const mail_send_wanted_page *event) {
    memset(flight, 0, sizeof *flight);
    memcpy(flight->reply_id, event->reply_id, MAIL_ID_BYTES);
    memcpy(flight->thread_id, event->thread_id, MAIL_ID_BYTES);
    flight->send_seq = event->send_seq;
    flight->channel = event->channel;
    flight->used = 1U;
}

void mail_actor_book_on_send_wanted_page(void *state, const ev_head *head,
                                         const mail_send_wanted_page *event) {
    mail_actor_state *holder = state;
    uint32_t slot;
    (void)head;
    if (!mail_actor_valid_send_wanted_page(event)) return;
    if (event->send_seq > holder->book.next_seq) holder->book.next_seq = event->send_seq;
    if (mail_actor_flight_slot(&holder->book, event->reply_id) != MAIL_ACTOR_NO_SLOT) return;
    if (mail_actor_flight_for_thread(&holder->book, event->thread_id) != NULL) return;
    slot = mail_actor_free_flight(&holder->book);
    if (slot == MAIL_ACTOR_NO_SLOT) return;
    mail_actor_fill_flight_page(&holder->book.flights[slot], event);
    mail_actor_recount(&holder->book);
}
