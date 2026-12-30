#include <string.h>

#include "lib/base/core/units.h"
#include "systems/inbox/sources/hooks_send/src/hooks_send_internal.h"

enum { DOTS_BYTES = sizeof ".." - 1 };

bool hooks_send_all_zero(const uint8_t *bytes, size_t count) {
    uint8_t seen = 0U;
    if (bytes == NULL) return true;
    for (size_t index = 0U; index < count; index++) seen |= bytes[index];
    return seen == 0U;
}

void hooks_send_bump(uint32_t *counter) {
    if (*counter < UINT32_MAX) *counter += 1U;
}

uint32_t hooks_send_next_call(uint32_t current_call) {
    return current_call == UINT32_MAX ? 1U : current_call + 1U;
}

uint32_t hooks_send_clamp_retry(uint32_t first, uint32_t second) {
    uint32_t chosen = first > second ? first : second;
    return chosen > HOOKS_SEND_RETRY_MAX_S ? (uint32_t)HOOKS_SEND_RETRY_MAX_S : chosen;
}

int64_t hooks_send_time_seconds(int64_t time_us) {
    int64_t secs;
    int64_t rem;
    if (time_us <= 0) return 0;
    secs = time_us / CORE_MICROS_PER_SECOND;
    rem = time_us % CORE_MICROS_PER_SECOND;
    return rem < 0 ? secs - 1 : secs;
}

static bool hooks_send_segment_byte(unsigned char symbol) {
    if ((symbol >= 'A' && symbol <= 'Z') || (symbol >= 'a' && symbol <= 'z')) return true;
    if (symbol >= '0' && symbol <= '9') return true;
    return symbol == '-' || symbol == '.' || symbol == '_' || symbol == '~';
}

static bool hooks_send_segment_range(const char *bytes, uint32_t length) {
    if (bytes == NULL) return false;
    if (length < 1U) return false;
    return length <= HOOKS_SEND_ID_MAX_BYTES;
}

static bool hooks_send_segment_dot_run(const char *bytes, uint32_t length) {
    if (bytes[0] != '.') return true;
    if (length == 1U) return false;
    return !(length == DOTS_BYTES && bytes[1] == '.');
}

bool hooks_send_segment_ok(const char *bytes, uint32_t length) {
    if (!hooks_send_segment_range(bytes, length)) return false;
    if (!hooks_send_segment_dot_run(bytes, length)) return false;
    for (uint32_t index = 0U; index < length; index++) {
        if (!hooks_send_segment_byte((unsigned char)bytes[index])) return false;
    }
    return true;
}

bool hooks_send_comment_channel(uint8_t channel) {
    return channel == SOURCES_CHANNEL_PAGE_COMMENT || channel == SOURCES_CHANNEL_INSTAGRAM_COMMENT;
}

bool hooks_send_message_channel(uint8_t channel) {
    return channel == SOURCES_CHANNEL_PAGE_MESSAGE || channel == SOURCES_CHANNEL_INSTAGRAM_MESSAGE;
}

uint16_t hooks_send_comment_operation(uint8_t channel) {
    return channel == SOURCES_CHANNEL_INSTAGRAM_COMMENT
               ? SOURCES_OP_REPLY_INSTAGRAM_COMMENT : SOURCES_OP_REPLY_COMMENT;
}

uint16_t hooks_send_message_operation(uint8_t channel) {
    return channel == SOURCES_CHANNEL_INSTAGRAM_MESSAGE
               ? SOURCES_OP_REPLY_INSTAGRAM_MESSAGE : SOURCES_OP_REPLY_MESSAGE;
}

bool hooks_send_operation_is_message(uint16_t operation) {
    return operation == SOURCES_OP_REPLY_MESSAGE ||
           operation == SOURCES_OP_REPLY_INSTAGRAM_MESSAGE;
}

uint16_t hooks_send_service_for(uint16_t operation) {
    if (operation == SOURCES_OP_REPLY_COMMENT ||
        operation == SOURCES_OP_REPLY_MESSAGE) {
        return SOURCES_SERVICE_PAGE_SEND;
    }
    if (operation == SOURCES_OP_REPLY_INSTAGRAM_COMMENT ||
        operation == SOURCES_OP_REPLY_INSTAGRAM_MESSAGE) {
        return SOURCES_SERVICE_INSTAGRAM_SEND;
    }
    return 0U;
}

bool hooks_send_route_valid(uint16_t service, uint16_t operation) {
    uint16_t wanted = hooks_send_service_for(operation);
    return wanted != 0U && wanted == service;
}

bool hooks_send_want_arg_matches(const hooks_send_item *item, const outcall_want *event) {
    hooks_send_arg arg;
    if (item == NULL || event == NULL || event->call == 0U) return false;
    memcpy(&arg, event->arg, sizeof arg);
    if (!hooks_send_all_zero(arg.reserved, sizeof arg.reserved)) return false;
    if (item->send_seq != arg.send_seq) return false;
    return memcmp(item->reply_id, arg.reply_id, SOURCES_REPLY_ID_BYTES) == 0;
}

bool hooks_send_go_arg_matches(const hooks_send_item *item, const outcall_go *event) {
    hooks_send_arg arg;
    if (item == NULL || event == NULL) return false;
    memcpy(&arg, event->arg, sizeof arg);
    if (!hooks_send_all_zero(arg.reserved, sizeof arg.reserved)) return false;
    if (item->send_seq != arg.send_seq) return false;
    return memcmp(item->reply_id, arg.reply_id, SOURCES_REPLY_ID_BYTES) == 0;
}

bool hooks_send_window_closed(const hooks_send_item *item, const ev_head *head) {
    if (item == NULL || head == NULL || item->window_closes_utc <= 0) return false;
    return hooks_send_time_seconds(head->time_us) >= item->window_closes_utc;
}

uint32_t hooks_send_find_slot_reply(const hooks_send_book *book, const uint8_t reply_id[SOURCES_REPLY_ID_BYTES]) {
    if (book == NULL || reply_id == NULL) return HOOKS_SEND_NO_SLOT;
    for (uint32_t index = 0U; index < HOOKS_SEND_QUEUE_CAP; index++) {
        if (book->items[index].state == HOOKS_SEND_SLOT_EMPTY) continue;
        if (memcmp(book->items[index].reply_id, reply_id, SOURCES_REPLY_ID_BYTES) == 0) return index;
    }
    return HOOKS_SEND_NO_SLOT;
}

uint32_t hooks_send_find_slot_call(const hooks_send_book *book, uint32_t call) {
    if (book == NULL || call == 0U) return HOOKS_SEND_NO_SLOT;
    for (uint32_t index = 0U; index < HOOKS_SEND_QUEUE_CAP; index++) {
        if (book->items[index].state == HOOKS_SEND_SLOT_EMPTY) continue;
        if (book->items[index].call == call) return index;
    }
    return HOOKS_SEND_NO_SLOT;
}

uint32_t hooks_send_find_slot_go(const hooks_send_book *book, uint64_t go_seq) {
    if (book == NULL || go_seq == 0U) return HOOKS_SEND_NO_SLOT;
    for (uint32_t index = 0U; index < HOOKS_SEND_QUEUE_CAP; index++) {
        const hooks_send_item *item = &book->items[index];
        if (item->state != HOOKS_SEND_SLOT_IN_FLIGHT || item->has_go == 0U) continue;
        if (item->go_seq == go_seq) return index;
    }
    return HOOKS_SEND_NO_SLOT;
}

uint32_t hooks_send_find_free_slot(const hooks_send_book *book) {
    for (uint32_t index = 0U; index < HOOKS_SEND_QUEUE_CAP; index++) {
        if (book->items[index].state == HOOKS_SEND_SLOT_EMPTY) return index;
    }
    return HOOKS_SEND_NO_SLOT;
}

bool hooks_send_has_active(const hooks_send_book *book) {
    for (uint32_t index = 0U; index < HOOKS_SEND_QUEUE_CAP; index++) {
        uint8_t state = book->items[index].state;
        if (state == HOOKS_SEND_SLOT_WANTED || state == HOOKS_SEND_SLOT_IN_FLIGHT ||
            state == HOOKS_SEND_SLOT_CANCELLED) {
            return true;
        }
    }
    return false;
}

void hooks_send_recount(hooks_send_book *book) {
    uint32_t active = 0U;
    for (uint32_t index = 0U; index < HOOKS_SEND_QUEUE_CAP; index++) {
        if (book->items[index].state != HOOKS_SEND_SLOT_EMPTY) active += 1U;
    }
    book->active_count = active;
}

const hooks_send_item *hooks_send_find_reply(const hooks_send_book *book,
                                            const uint8_t reply_id[SOURCES_REPLY_ID_BYTES]) {
    uint32_t slot = hooks_send_find_slot_reply(book, reply_id);
    return slot == HOOKS_SEND_NO_SLOT ? NULL : &book->items[slot];
}

bool hooks_send_busy(const hooks_send_book *book) {
    return book != NULL && hooks_send_has_active(book);
}

uint32_t hooks_send_pending_count(const hooks_send_book *book) {
    return book == NULL ? 0U : book->active_count;
}
