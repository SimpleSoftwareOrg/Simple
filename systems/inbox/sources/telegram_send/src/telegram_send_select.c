#include <string.h>

#include "lib/base/core/units.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/telegram_send/src/telegram_send_internal.h"

static void telegram_send_wipe_chars(char *room, size_t count) {
    volatile char *cursor = room;
    for (size_t index = 0U; index < count; index++) cursor[index] = 0;
}

static void telegram_send_put_i64(core_buf_t *buf, int64_t value) {
    uint64_t mag = value < 0 ? (uint64_t)(-(value + 1)) + 1U : (uint64_t)value;
    if (value < 0) core_buf_put_char(buf, '-');
    core_buf_put_u64(buf, mag);
}

bool telegram_send_far_id_hash(int64_t message_id, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    char room[TELEGRAM_SEND_PREIMAGE_BYTES];
    core_buf_t buf;
    bool hashed = false;
    if (out_hash == NULL || message_id <= 0) return false;
    if (!core_buf_init(&buf, room, sizeof room)) return false;
    core_buf_put_str(&buf, core_str_from_cstr("tg:sent:"));
    telegram_send_put_i64(&buf, message_id);
    if (!core_buf_overflow(&buf)) hashed = sha256_of(core_buf_cstr(&buf), core_buf_len(&buf), out_hash);
    telegram_send_wipe_chars(room, sizeof room);
    return hashed;
}

bool telegram_send_all_zero(const uint8_t *bytes, size_t count) {
    uint8_t seen = 0U;
    if (bytes == NULL) return true;
    for (size_t index = 0U; index < count; index++) seen |= bytes[index];
    return seen == 0U;
}

bool telegram_send_go_arg_matches(const telegram_send_item *item, const outcall_go *event) {
    telegram_send_arg arg;
    if (item == NULL || event == NULL) return false;
    memcpy(&arg, event->arg, sizeof arg);
    if (!telegram_send_all_zero(arg.reserved, sizeof arg.reserved)) return false;
    if (item->send_seq != arg.send_seq) return false;
    return memcmp(item->reply_id, arg.reply_id, SOURCES_REPLY_ID_BYTES) == 0;
}

void telegram_send_bump(uint32_t *counter) {
    if (*counter < UINT32_MAX) *counter += 1U;
}

uint32_t telegram_send_next_call(uint32_t current_call) {
    return current_call == UINT32_MAX ? 1U : current_call + 1U;
}

uint32_t telegram_send_clamp_retry(uint32_t first, uint32_t second) {
    uint32_t chosen = first > second ? first : second;
    return chosen > TELEGRAM_SEND_RETRY_MAX_S ? (uint32_t)TELEGRAM_SEND_RETRY_MAX_S : chosen;
}

int64_t telegram_send_time_seconds(int64_t time_us) {
    int64_t secs;
    int64_t rem;
    if (time_us <= 0) return 0;
    secs = time_us / CORE_MICROS_PER_SECOND;
    rem = time_us % CORE_MICROS_PER_SECOND;
    return rem < 0 ? secs - 1 : secs;
}

uint32_t telegram_send_find_slot_reply(const telegram_send_book *book, const uint8_t reply_id[SOURCES_REPLY_ID_BYTES]) {
    if (book == NULL || reply_id == NULL) return TELEGRAM_SEND_NO_SLOT;
    for (uint32_t index = 0U; index < TELEGRAM_SEND_QUEUE_CAP; index++) {
        if (book->items[index].state == TELEGRAM_SEND_SLOT_EMPTY) continue;
        if (memcmp(book->items[index].reply_id, reply_id, SOURCES_REPLY_ID_BYTES) == 0) return index;
    }
    return TELEGRAM_SEND_NO_SLOT;
}

uint32_t telegram_send_find_slot_call(const telegram_send_book *book, uint32_t call) {
    if (book == NULL || call == 0U) return TELEGRAM_SEND_NO_SLOT;
    for (uint32_t index = 0U; index < TELEGRAM_SEND_QUEUE_CAP; index++) {
        if (book->items[index].state == TELEGRAM_SEND_SLOT_EMPTY) continue;
        if (book->items[index].call == call) return index;
    }
    return TELEGRAM_SEND_NO_SLOT;
}

uint32_t telegram_send_find_slot_go(const telegram_send_book *book, uint64_t go_seq) {
    if (book == NULL || go_seq == 0U) return TELEGRAM_SEND_NO_SLOT;
    for (uint32_t index = 0U; index < TELEGRAM_SEND_QUEUE_CAP; index++) {
        const telegram_send_item *item = &book->items[index];
        if (item->state != TELEGRAM_SEND_SLOT_IN_FLIGHT || item->has_go == 0U) continue;
        if (item->go_seq == go_seq) return index;
    }
    return TELEGRAM_SEND_NO_SLOT;
}

uint32_t telegram_send_find_free_slot(const telegram_send_book *book) {
    for (uint32_t index = 0U; index < TELEGRAM_SEND_QUEUE_CAP; index++) {
        if (book->items[index].state == TELEGRAM_SEND_SLOT_EMPTY) return index;
    }
    return TELEGRAM_SEND_NO_SLOT;
}

bool telegram_send_has_active(const telegram_send_book *book) {
    for (uint32_t index = 0U; index < TELEGRAM_SEND_QUEUE_CAP; index++) {
        uint8_t state = book->items[index].state;
        if (state == TELEGRAM_SEND_SLOT_WANTED || state == TELEGRAM_SEND_SLOT_IN_FLIGHT ||
            state == TELEGRAM_SEND_SLOT_CANCELLED) {
            return true;
        }
    }
    return false;
}

void telegram_send_recount(telegram_send_book *book) {
    uint32_t active = 0U;
    for (uint32_t index = 0U; index < TELEGRAM_SEND_QUEUE_CAP; index++) {
        if (book->items[index].state != TELEGRAM_SEND_SLOT_EMPTY) active += 1U;
    }
    book->active_count = active;
}

const telegram_send_item *telegram_send_find_reply(const telegram_send_book *book,
                                                   const uint8_t reply_id[SOURCES_REPLY_ID_BYTES]) {
    uint32_t slot = telegram_send_find_slot_reply(book, reply_id);
    return slot == TELEGRAM_SEND_NO_SLOT ? NULL : &book->items[slot];
}

bool telegram_send_busy(const telegram_send_book *book) {
    return book != NULL && telegram_send_has_active(book);
}

uint32_t telegram_send_pending_count(const telegram_send_book *book) {
    return book == NULL ? 0U : book->active_count;
}
