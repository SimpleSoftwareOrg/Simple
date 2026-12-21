#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync_fold/chan_sync_fold.h"

enum {
    CHAN_SYNC_FOLD_FUZZ_TAIL_BYTES = 160,
    CHAN_SYNC_FOLD_FUZZ_MAX_STEPS = 16
};

typedef struct chan_sync_fold_fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t pos;
} chan_sync_fold_fuzz_cursor;

static chan_sync_book chan_sync_fold_fuzz_book;
static ev_head chan_sync_fold_fuzz_head;
static unsigned char chan_sync_fold_fuzz_tail[CHAN_SYNC_FOLD_FUZZ_TAIL_BYTES];

static uint8_t chan_sync_fold_fuzz_byte(chan_sync_fold_fuzz_cursor *cursor) {
    if (cursor->pos >= cursor->size) return 0;
    return cursor->data[cursor->pos++];
}

static void chan_sync_fold_fuzz_copy(chan_sync_fold_fuzz_cursor *cursor, void *out, size_t count) {
    size_t left = cursor->pos < cursor->size ? cursor->size - cursor->pos : 0;
    size_t copy = left < count ? left : count;
    memset(out, 0, count);
    if (copy > 0) memcpy(out, cursor->data + cursor->pos, copy);
    cursor->pos += copy;
}

static void chan_sync_fold_fuzz_fill_tail(chan_sync_fold_fuzz_cursor *cursor, uint32_t length) {
    uint32_t bounded = length >= CHAN_SYNC_FOLD_FUZZ_TAIL_BYTES ? CHAN_SYNC_FOLD_FUZZ_TAIL_BYTES - 1 : length;
    chan_sync_fold_fuzz_copy(cursor, chan_sync_fold_fuzz_tail, bounded);
}

static void chan_sync_fold_fuzz_switch(chan_sync_fold_fuzz_cursor *cursor) {
    channels_switch_set event;
    chan_sync_fold_fuzz_copy(cursor, &event, sizeof event);
    chan_sync_book_on_switch_set(&chan_sync_fold_fuzz_book, &chan_sync_fold_fuzz_head, &event);
}

static void chan_sync_fold_fuzz_started(chan_sync_fold_fuzz_cursor *cursor) {
    channels_started event;
    chan_sync_fold_fuzz_copy(cursor, &event, sizeof event);
    chan_sync_fold_fuzz_copy(cursor, &chan_sync_fold_fuzz_head.time_us,
                             sizeof chan_sync_fold_fuzz_head.time_us);
    chan_sync_book_on_started(&chan_sync_fold_fuzz_book, &chan_sync_fold_fuzz_head, &event);
}

static void chan_sync_fold_fuzz_carousel(chan_sync_fold_fuzz_cursor *cursor) {
    channels_carousel_item_ready event;
    uint32_t length = chan_sync_fold_fuzz_byte(cursor) % CHAN_SYNC_FOLD_FUZZ_TAIL_BYTES;
    chan_sync_fold_fuzz_copy(cursor, &event, sizeof event);
    chan_sync_fold_fuzz_fill_tail(cursor, length);
    ev_bytes tail = {.bytes = chan_sync_fold_fuzz_tail, .len = length};
    chan_sync_book_on_carousel_item_ready(&chan_sync_fold_fuzz_book, &chan_sync_fold_fuzz_head, &event, tail);
}

static void chan_sync_fold_fuzz_ended(chan_sync_fold_fuzz_cursor *cursor) {
    channels_ended event;
    uint32_t length = chan_sync_fold_fuzz_byte(cursor) % CHAN_SYNC_FOLD_FUZZ_TAIL_BYTES;
    chan_sync_fold_fuzz_copy(cursor, &event, sizeof event);
    chan_sync_fold_fuzz_fill_tail(cursor, length);
    ev_bytes tail = {.bytes = chan_sync_fold_fuzz_tail, .len = length};
    chan_sync_book_on_ended(&chan_sync_fold_fuzz_book, &chan_sync_fold_fuzz_head, &event, tail);
}

static void chan_sync_fold_fuzz_stage(chan_sync_fold_fuzz_cursor *cursor) {
    uint8_t index = chan_sync_fold_fuzz_byte(cursor) % CHAN_SYNC_QUEUE_CAP;
    uint8_t stage = chan_sync_fold_fuzz_byte(cursor);
    chan_sync_item_set_stage(&chan_sync_fold_fuzz_book.items[index], stage);
}

static void chan_sync_fold_fuzz_step(chan_sync_fold_fuzz_cursor *cursor, uint8_t choice) {
    if (choice == 0) chan_sync_fold_fuzz_switch(cursor);
    else if (choice == 1) chan_sync_fold_fuzz_started(cursor);
    else if (choice == 2) chan_sync_fold_fuzz_carousel(cursor);
    else if (choice == 3) chan_sync_fold_fuzz_ended(cursor);
    else chan_sync_fold_fuzz_stage(cursor);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    chan_sync_fold_fuzz_cursor cursor = {.data = data, .size = size, .pos = 0};
    uint8_t count;
    memset(&chan_sync_fold_fuzz_book, 0, sizeof chan_sync_fold_fuzz_book);
    memset(&chan_sync_fold_fuzz_head, 0, sizeof chan_sync_fold_fuzz_head);
    memset(chan_sync_fold_fuzz_tail, 0, sizeof chan_sync_fold_fuzz_tail);
    count = (uint8_t)(chan_sync_fold_fuzz_byte(&cursor) % CHAN_SYNC_FOLD_FUZZ_MAX_STEPS);
    for (uint8_t index = 0; index < count; index++) {
        chan_sync_fold_fuzz_step(&cursor, chan_sync_fold_fuzz_byte(&cursor));
    }
    return 0;
}
