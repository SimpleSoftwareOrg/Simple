#include <string.h>

#include "lib/base/core/units.h"
#include "systems/inbox/sources/reviews_send/src/reviews_send_internal.h"

bool reviews_send_all_zero(const uint8_t *bytes, size_t count) {
    uint8_t seen = 0U;
    if (bytes == NULL) return true;
    for (size_t index = 0U; index < count; index++) seen |= bytes[index];
    return seen == 0U;
}

bool reviews_send_operation_ok(uint16_t operation) {
    return operation == SOURCES_OP_REPLY_REVIEW || operation == SOURCES_OP_REFRESH_TOKEN;
}

bool reviews_send_should_retry(const reviews_send_item *item, const outcall_done *event) {
    if (event->outcome != OUTCALL_OUTCOME_LIMITED || event->retry_after_s == 0U) return false;
    if (item->token_step == REVIEWS_SEND_TOKEN_ASKED) return false;
    return item->attempts < REVIEWS_SEND_MAX_ATTEMPTS;
}

bool reviews_send_go_matches(const reviews_send_item *item, const outcall_go *event) {
    reviews_send_arg arg;
    if (item == NULL || event == NULL) return false;
    if ((item->token_step == REVIEWS_SEND_TOKEN_ASKED) != (event->operation == SOURCES_OP_REFRESH_TOKEN)) {
        return false;
    }
    memcpy(&arg, event->arg, sizeof arg);
    if (!reviews_send_all_zero(arg.reserved, sizeof arg.reserved)) return false;
    if (item->send_seq != arg.send_seq) return false;
    return memcmp(item->reply_id, arg.reply_id, SOURCES_REPLY_ID_BYTES) == 0;
}

void reviews_send_bump(uint32_t *counter) {
    if (*counter < UINT32_MAX) *counter += 1U;
}

uint32_t reviews_send_next_call(uint32_t current_call) {
    return current_call == UINT32_MAX ? 1U : current_call + 1U;
}

uint32_t reviews_send_clamp_retry(uint32_t first, uint32_t second) {
    uint32_t chosen = first > second ? first : second;
    return chosen > REVIEWS_SEND_RETRY_MAX_S ? (uint32_t)REVIEWS_SEND_RETRY_MAX_S : chosen;
}

int64_t reviews_send_time_seconds(int64_t time_us) {
    int64_t secs;
    int64_t rem;
    if (time_us <= 0) return 0;
    secs = time_us / CORE_MICROS_PER_SECOND;
    rem = time_us % CORE_MICROS_PER_SECOND;
    return rem < 0 ? secs - 1 : secs;
}

uint32_t reviews_send_find_slot_reply(const reviews_send_book *book, const uint8_t reply_id[SOURCES_REPLY_ID_BYTES]) {
    if (book == NULL || reply_id == NULL) return REVIEWS_SEND_NO_SLOT;
    for (uint32_t index = 0U; index < REVIEWS_SEND_QUEUE_CAP; index++) {
        if (book->items[index].state == REVIEWS_SEND_SLOT_EMPTY) continue;
        if (memcmp(book->items[index].reply_id, reply_id, SOURCES_REPLY_ID_BYTES) == 0) return index;
    }
    return REVIEWS_SEND_NO_SLOT;
}

uint32_t reviews_send_find_slot_call(const reviews_send_book *book, uint32_t call) {
    if (book == NULL || call == 0U) return REVIEWS_SEND_NO_SLOT;
    for (uint32_t index = 0U; index < REVIEWS_SEND_QUEUE_CAP; index++) {
        if (book->items[index].state == REVIEWS_SEND_SLOT_EMPTY) continue;
        if (book->items[index].call == call) return index;
    }
    return REVIEWS_SEND_NO_SLOT;
}

uint32_t reviews_send_find_slot_go(const reviews_send_book *book, uint64_t go_seq) {
    if (book == NULL || go_seq == 0U) return REVIEWS_SEND_NO_SLOT;
    for (uint32_t index = 0U; index < REVIEWS_SEND_QUEUE_CAP; index++) {
        const reviews_send_item *item = &book->items[index];
        if (item->state != REVIEWS_SEND_SLOT_IN_FLIGHT || item->has_go == 0U) continue;
        if (item->go_seq == go_seq) return index;
    }
    return REVIEWS_SEND_NO_SLOT;
}

uint32_t reviews_send_find_free_slot(const reviews_send_book *book) {
    for (uint32_t index = 0U; index < REVIEWS_SEND_QUEUE_CAP; index++) {
        if (book->items[index].state == REVIEWS_SEND_SLOT_EMPTY) return index;
    }
    return REVIEWS_SEND_NO_SLOT;
}

bool reviews_send_has_active(const reviews_send_book *book) {
    for (uint32_t index = 0U; index < REVIEWS_SEND_QUEUE_CAP; index++) {
        uint8_t state = book->items[index].state;
        if (state == REVIEWS_SEND_SLOT_WANTED || state == REVIEWS_SEND_SLOT_IN_FLIGHT ||
            state == REVIEWS_SEND_SLOT_CANCELLED) {
            return true;
        }
    }
    return false;
}

void reviews_send_recount(reviews_send_book *book) {
    uint32_t active = 0U;
    for (uint32_t index = 0U; index < REVIEWS_SEND_QUEUE_CAP; index++) {
        if (book->items[index].state != REVIEWS_SEND_SLOT_EMPTY) active += 1U;
    }
    book->active_count = active;
}

const reviews_send_item *reviews_send_find_reply(const reviews_send_book *book,
                                                 const uint8_t reply_id[SOURCES_REPLY_ID_BYTES]) {
    uint32_t slot = reviews_send_find_slot_reply(book, reply_id);
    return slot == REVIEWS_SEND_NO_SLOT ? NULL : &book->items[slot];
}

bool reviews_send_busy(const reviews_send_book *book) {
    return book != NULL && reviews_send_has_active(book);
}

uint32_t reviews_send_pending_count(const reviews_send_book *book) {
    return book == NULL ? 0U : book->active_count;
}
