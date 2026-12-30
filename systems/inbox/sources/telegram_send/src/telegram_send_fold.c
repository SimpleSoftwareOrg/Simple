#include <string.h>

#include "systems/inbox/sources/telegram_send/src/telegram_send_internal.h"

bool telegram_send_valid_wanted(const sources_send_wanted *event) {
    if (event->channel != SOURCES_CHANNEL_TELEGRAM || event->send_seq == 0U) return false;
    if (!telegram_send_all_zero(event->reserved, sizeof event->reserved)) return false;
    if (event->text_bytes == 0U || event->text_bytes > TELEGRAM_SEND_TEXT_MAX_BYTES) return false;
    if (event->recipient_blob_bytes == 0U || event->recipient_blob_bytes > TELEGRAM_SEND_CHAT_MAX_BYTES) {
        return false;
    }
    if (telegram_send_all_zero(event->reply_id, SOURCES_REPLY_ID_BYTES)) return false;
    if (telegram_send_all_zero(event->recipient_blob_hash, SOURCES_HASH_BYTES)) return false;
    return !telegram_send_all_zero(event->text_hash, SOURCES_HASH_BYTES);
}

static void telegram_send_fill_queued(telegram_send_item *item, const sources_send_wanted *event) {
    memset(item, 0, sizeof *item);
    item->send_seq = event->send_seq;
    memcpy(item->reply_id, event->reply_id, SOURCES_REPLY_ID_BYTES);
    memcpy(item->recipient_blob_hash, event->recipient_blob_hash, SOURCES_HASH_BYTES);
    memcpy(item->text_hash, event->text_hash, SOURCES_HASH_BYTES);
    item->text_bytes = event->text_bytes;
    item->recipient_blob_bytes = event->recipient_blob_bytes;
    item->state = TELEGRAM_SEND_SLOT_QUEUED;
}

void telegram_send_book_on_send_wanted(void *state, const ev_head *head, const sources_send_wanted *event) {
    telegram_send_state *holder = state;
    telegram_send_book *book = &holder->book;
    uint32_t slot;
    (void)head;
    if (!telegram_send_valid_wanted(event)) return;
    if (telegram_send_find_slot_reply(book, event->reply_id) != TELEGRAM_SEND_NO_SLOT) return;
    slot = telegram_send_find_free_slot(book);
    if (slot == TELEGRAM_SEND_NO_SLOT) return;
    telegram_send_fill_queued(&book->items[slot], event);
    telegram_send_recount(book);
}

void telegram_send_book_on_send_cancel(void *state, const ev_head *head, const sources_send_cancel *event) {
    telegram_send_state *holder = state;
    telegram_send_book *book = &holder->book;
    uint32_t slot;
    (void)head;
    if (event == NULL || !telegram_send_all_zero(event->reserved, sizeof event->reserved)) return;
    slot = telegram_send_find_slot_reply(book, event->reply_id);
    if (slot == TELEGRAM_SEND_NO_SLOT) return;
    if (book->items[slot].state == TELEGRAM_SEND_SLOT_WANTED) {
        book->items[slot].state = TELEGRAM_SEND_SLOT_CANCELLED;
        book->items[slot].cancel_reason = event->reason;
    }
}

void telegram_send_book_on_send_ended(void *state, const ev_head *head, const sources_send_ended *event) {
    telegram_send_state *holder = state;
    telegram_send_book *book = &holder->book;
    uint32_t slot;
    (void)head;
    if (event == NULL) return;
    slot = telegram_send_find_slot_reply(book, event->reply_id);
    if (slot != TELEGRAM_SEND_NO_SLOT) memset(&book->items[slot], 0, sizeof book->items[slot]);
    if (event->outcome == SOURCES_SEND_OUTCOME_SENT) telegram_send_bump(&book->sent_count);
    else if (event->outcome == SOURCES_SEND_OUTCOME_FAILED) telegram_send_bump(&book->failed_count);
    else if (event->outcome == SOURCES_SEND_OUTCOME_UNKNOWN) telegram_send_bump(&book->unknown_count);
    telegram_send_recount(book);
}

void telegram_send_book_on_outcall_want(void *state, const ev_head *head, const outcall_want *event) {
    telegram_send_state *holder = state;
    telegram_send_book *book = &holder->book;
    telegram_send_arg arg;
    uint32_t slot;
    (void)head;
    if (event == NULL || event->service != SOURCES_SERVICE_TELEGRAM_SEND) return;
    memcpy(&arg, event->arg, sizeof arg);
    slot = telegram_send_find_slot_reply(book, arg.reply_id);
    if (slot == TELEGRAM_SEND_NO_SLOT) return;
    book->last_call = event->call;
    book->items[slot].call = event->call;
    book->items[slot].state = TELEGRAM_SEND_SLOT_WANTED;
    book->items[slot].left_s = 0U;
    book->items[slot].has_go = 0U;
    book->items[slot].go_seq = 0U;
    if (book->items[slot].attempts < UINT8_MAX) book->items[slot].attempts += 1U;
}

void telegram_send_book_on_outcall_go(void *state, const ev_head *head, const outcall_go *event) {
    telegram_send_state *holder = state;
    telegram_send_book *book = &holder->book;
    uint32_t slot;
    if (head == NULL || event == NULL || event->service != SOURCES_SERVICE_TELEGRAM_SEND ||
        event->operation != SOURCES_OP_SEND_MESSAGE) return;
    slot = telegram_send_find_slot_call(book, event->call);
    if (slot == TELEGRAM_SEND_NO_SLOT || book->items[slot].state != TELEGRAM_SEND_SLOT_WANTED) return;
    if (!telegram_send_go_arg_matches(&book->items[slot], event)) return;
    book->items[slot].state = TELEGRAM_SEND_SLOT_IN_FLIGHT;
    book->items[slot].go_seq = head->seq;
    book->items[slot].go_starts = event->starts;
    book->items[slot].has_go = 1U;
}

void telegram_send_book_on_outcall_done(void *state, const ev_head *head, const outcall_done *event) {
    telegram_send_state *holder = state;
    telegram_send_book *book = &holder->book;
    uint32_t slot;
    (void)head;
    if (event == NULL || event->service != SOURCES_SERVICE_TELEGRAM_SEND) return;
    slot = telegram_send_find_slot_call(book, event->call);
    if (slot == TELEGRAM_SEND_NO_SLOT) return;
    if (event->outcome == OUTCALL_OUTCOME_LIMITED && event->retry_after_s > 0U &&
        book->items[slot].attempts < TELEGRAM_SEND_MAX_ATTEMPTS) {
        book->items[slot].state = TELEGRAM_SEND_SLOT_RETRY_WAIT;
        book->items[slot].left_s = telegram_send_clamp_retry(event->retry_after_s, 0U);
        book->items[slot].call = 0U;
        book->items[slot].go_seq = 0U;
        book->items[slot].has_go = 0U;
    }
}

void telegram_send_book_on_clock_tick(void *state, const ev_head *head, const clock_tick *event) {
    telegram_send_state *holder = state;
    telegram_send_book *book = &holder->book;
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
    for (uint32_t index = 0U; index < TELEGRAM_SEND_QUEUE_CAP; index++) {
        if (book->items[index].state != TELEGRAM_SEND_SLOT_RETRY_WAIT) continue;
        book->items[index].left_s = delta >= book->items[index].left_s ? 0U : book->items[index].left_s - delta;
    }
}

void telegram_send_book_on_clock_wake(void *state, const ev_head *head, const clock_wake *event) {
    telegram_send_state *holder = state;
    (void)head;
    if (event != NULL) holder->book.wake_s = event->after_s;
}
