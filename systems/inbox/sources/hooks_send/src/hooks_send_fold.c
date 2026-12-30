#include <string.h>

#include "systems/inbox/sources/hooks_send/src/hooks_send_internal.h"

bool hooks_send_valid_wanted(const sources_send_wanted *event) {
    if (!hooks_send_comment_channel(event->channel) || event->send_seq == 0U) return false;
    if (!hooks_send_all_zero(event->reserved, sizeof event->reserved)) return false;
    if (event->text_bytes == 0U || event->text_bytes > HOOKS_SEND_TEXT_MAX_BYTES) return false;
    if (event->recipient_blob_bytes == 0U || event->recipient_blob_bytes > HOOKS_SEND_RECIPIENT_MAX_BYTES) {
        return false;
    }
    if (hooks_send_all_zero(event->reply_id, SOURCES_REPLY_ID_BYTES)) return false;
    if (hooks_send_all_zero(event->recipient_blob_hash, SOURCES_HASH_BYTES)) return false;
    return !hooks_send_all_zero(event->text_hash, SOURCES_HASH_BYTES);
}

static bool hooks_send_lengths_valid(uint32_t text_bytes, uint32_t recipient_bytes) {
    if (text_bytes == 0U || text_bytes > HOOKS_SEND_TEXT_MAX_BYTES) return false;
    if (recipient_bytes == 0U || recipient_bytes > HOOKS_SEND_RECIPIENT_MAX_BYTES) return false;
    return true;
}

static bool hooks_send_hashes_present(const uint8_t reply_id[SOURCES_REPLY_ID_BYTES], const uint8_t recipient_hash[SOURCES_HASH_BYTES],
                                      const uint8_t text_hash[SOURCES_HASH_BYTES]) {
    if (hooks_send_all_zero(reply_id, SOURCES_REPLY_ID_BYTES)) return false;
    if (hooks_send_all_zero(recipient_hash, SOURCES_HASH_BYTES)) return false;
    return !hooks_send_all_zero(text_hash, SOURCES_HASH_BYTES);
}

bool hooks_send_valid_wanted_page(const sources_send_wanted_page *event) {
    if (event == NULL || !hooks_send_message_channel(event->channel) || event->send_seq == 0U) return false;
    if (!hooks_send_all_zero(event->reserved, sizeof event->reserved)) return false;
    if (event->window_closes_utc < 0) return false;
    if (!hooks_send_lengths_valid(event->text_bytes, event->recipient_blob_bytes)) return false;
    return hooks_send_hashes_present(event->reply_id, event->recipient_blob_hash, event->text_hash);
}

static void hooks_send_insert_queued(hooks_send_book *book, const hooks_send_item *staged) {
    uint32_t slot;
    if (hooks_send_find_slot_reply(book, staged->reply_id) != HOOKS_SEND_NO_SLOT) return;
    slot = hooks_send_find_free_slot(book);
    if (slot == HOOKS_SEND_NO_SLOT) return;
    book->items[slot] = *staged;
    hooks_send_recount(book);
}

static void hooks_send_fill_queued(hooks_send_item *item, const sources_send_wanted *event) {
    memset(item, 0, sizeof *item);
    item->send_seq = event->send_seq;
    memcpy(item->reply_id, event->reply_id, SOURCES_REPLY_ID_BYTES);
    memcpy(item->recipient_blob_hash, event->recipient_blob_hash, SOURCES_HASH_BYTES);
    memcpy(item->text_hash, event->text_hash, SOURCES_HASH_BYTES);
    item->text_bytes = event->text_bytes;
    item->recipient_blob_bytes = event->recipient_blob_bytes;
    item->operation = hooks_send_comment_operation(event->channel);
    item->state = HOOKS_SEND_SLOT_QUEUED;
}

static void hooks_send_fill_queued_page(hooks_send_item *item, const sources_send_wanted_page *event) {
    memset(item, 0, sizeof *item);
    item->send_seq = event->send_seq;
    memcpy(item->reply_id, event->reply_id, SOURCES_REPLY_ID_BYTES);
    memcpy(item->recipient_blob_hash, event->recipient_blob_hash, SOURCES_HASH_BYTES);
    memcpy(item->text_hash, event->text_hash, SOURCES_HASH_BYTES);
    item->window_closes_utc = event->window_closes_utc;
    item->text_bytes = event->text_bytes;
    item->recipient_blob_bytes = event->recipient_blob_bytes;
    item->operation = hooks_send_message_operation(event->channel);
    item->state = HOOKS_SEND_SLOT_QUEUED;
}

void hooks_send_book_on_send_wanted(void *state, const ev_head *head, const sources_send_wanted *event) {
    hooks_send_state *holder = state;
    hooks_send_item staged;
    (void)head;
    if (!hooks_send_valid_wanted(event)) return;
    hooks_send_fill_queued(&staged, event);
    hooks_send_insert_queued(&holder->book, &staged);
}

void hooks_send_book_on_send_wanted_page(void *state, const ev_head *head,
                                         const sources_send_wanted_page *event) {
    hooks_send_state *holder = state;
    hooks_send_item staged;
    (void)head;
    if (!hooks_send_valid_wanted_page(event)) return;
    hooks_send_fill_queued_page(&staged, event);
    hooks_send_insert_queued(&holder->book, &staged);
}

void hooks_send_book_on_send_cancel(void *state, const ev_head *head,
                                    const sources_send_cancel *event) {
    hooks_send_state *holder = state;
    hooks_send_book *book = &holder->book;
    uint32_t slot;
    (void)head;
    if (event == NULL || !hooks_send_all_zero(event->reserved, sizeof event->reserved)) return;
    slot = hooks_send_find_slot_reply(book, event->reply_id);
    if (slot == HOOKS_SEND_NO_SLOT) return;
    if (book->items[slot].state == HOOKS_SEND_SLOT_WANTED) {
        book->items[slot].state = HOOKS_SEND_SLOT_CANCELLED;
        book->items[slot].cancel_reason = event->reason;
    }
}

void hooks_send_book_on_send_ended(void *state, const ev_head *head,
                                   const sources_send_ended *event) {
    hooks_send_state *holder = state;
    hooks_send_book *book = &holder->book;
    uint32_t slot;
    (void)head;
    if (event == NULL) return;
    slot = hooks_send_find_slot_reply(book, event->reply_id);
    if (slot != HOOKS_SEND_NO_SLOT) memset(&book->items[slot], 0, sizeof book->items[slot]);
    if (event->outcome == SOURCES_SEND_OUTCOME_SENT) hooks_send_bump(&book->sent_count);
    else if (event->outcome == SOURCES_SEND_OUTCOME_FAILED) hooks_send_bump(&book->failed_count);
    else if (event->outcome == SOURCES_SEND_OUTCOME_UNKNOWN) hooks_send_bump(&book->unknown_count);
    hooks_send_recount(book);
}

static void hooks_send_apply_want(hooks_send_book *book, uint32_t slot, uint32_t call) {
    book->last_call = call;
    book->items[slot].call = call;
    book->items[slot].state = HOOKS_SEND_SLOT_WANTED;
    book->items[slot].left_s = 0U;
    book->items[slot].has_go = 0U;
    book->items[slot].go_seq = 0U;
    if (book->items[slot].attempts < UINT8_MAX) book->items[slot].attempts += 1U;
}

void hooks_send_book_on_outcall_want(void *state, const ev_head *head,
                                     const outcall_want *event) {
    hooks_send_state *holder = state;
    hooks_send_book *book = &holder->book;
    hooks_send_arg arg;
    uint32_t slot;
    (void)head;
    if (event == NULL || !hooks_send_route_valid(event->service, event->operation)) return;
    memcpy(&arg, event->arg, sizeof arg);
    slot = hooks_send_find_slot_reply(book, arg.reply_id);
    if (slot == HOOKS_SEND_NO_SLOT || book->items[slot].operation != event->operation) return;
    if (!hooks_send_want_arg_matches(&book->items[slot], event)) return;
    hooks_send_apply_want(book, slot, event->call);
}

void hooks_send_book_on_outcall_go(void *state, const ev_head *head,
                                   const outcall_go *event) {
    hooks_send_state *holder = state;
    hooks_send_book *book = &holder->book;
    uint32_t slot;
    if (head == NULL || event == NULL || !hooks_send_route_valid(event->service, event->operation)) return;
    slot = hooks_send_find_slot_call(book, event->call);
    if (slot == HOOKS_SEND_NO_SLOT || book->items[slot].state != HOOKS_SEND_SLOT_WANTED) return;
    if (book->items[slot].operation != event->operation) return;
    if (!hooks_send_go_arg_matches(&book->items[slot], event)) return;
    if (hooks_send_window_closed(&book->items[slot], head)) return;
    book->items[slot].state = HOOKS_SEND_SLOT_IN_FLIGHT;
    book->items[slot].go_seq = head->seq;
    book->items[slot].go_starts = event->starts;
    book->items[slot].has_go = 1U;
}

void hooks_send_book_on_outcall_done(void *state, const ev_head *head,
                                     const outcall_done *event) {
    hooks_send_state *holder = state;
    hooks_send_book *book = &holder->book;
    uint32_t slot;
    (void)head;
    if (event == NULL) return;
    slot = hooks_send_find_slot_call(book, event->call);
    if (slot == HOOKS_SEND_NO_SLOT) return;
    if (hooks_send_service_for(book->items[slot].operation) != event->service) return;
    if (event->outcome == OUTCALL_OUTCOME_LIMITED && event->retry_after_s > 0U &&
        book->items[slot].attempts < HOOKS_SEND_MAX_ATTEMPTS) {
        book->items[slot].state = HOOKS_SEND_SLOT_RETRY_WAIT;
        book->items[slot].left_s = hooks_send_clamp_retry(event->retry_after_s, 0U);
        book->items[slot].call = 0U;
        book->items[slot].go_seq = 0U;
        book->items[slot].has_go = 0U;
    }
}

void hooks_send_book_on_clock_tick(void *state, const ev_head *head, const clock_tick *event) {
    hooks_send_state *holder = state;
    hooks_send_book *book = &holder->book;
    uint32_t delta = 0U;
    (void)head;
    if (event == NULL) return;
    if (book->tick_seen == 0U) {
        book->tick_seen = 1U;
        book->last_tick_s = event->at_s;
        return;
    }
    if (event->at_s >= book->last_tick_s) delta = event->at_s - book->last_tick_s;
    book->last_tick_s = event->at_s;
    for (uint32_t index = 0U; index < HOOKS_SEND_QUEUE_CAP; index++) {
        if (book->items[index].state != HOOKS_SEND_SLOT_RETRY_WAIT) continue;
        book->items[index].left_s = delta >= book->items[index].left_s ? 0U : book->items[index].left_s - delta;
    }
}

void hooks_send_book_on_clock_wake(void *state, const ev_head *head, const clock_wake *event) {
    hooks_send_state *holder = state;
    (void)head;
    if (event != NULL) holder->book.wake_s = event->after_s;
}
