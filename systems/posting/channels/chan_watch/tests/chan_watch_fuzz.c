#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"

enum { CHAN_WATCH_FUZZ_MAX_STEPS = 48, CHAN_WATCH_FUZZ_MAX_TAIL = 128 };

typedef struct chan_watch_fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t pos;
} chan_watch_fuzz_cursor;

static uint8_t take_byte(chan_watch_fuzz_cursor *cursor) {
    if (cursor->pos >= cursor->size) return 0;
    return cursor->data[cursor->pos++];
}

static uint32_t take_u32(chan_watch_fuzz_cursor *cursor) {
    uint32_t value = 0;
    for (uint32_t shift = 0; shift < 32; shift += 8) {
        value |= (uint32_t)take_byte(cursor) << shift;
    }
    return value;
}

static void take_bytes(chan_watch_fuzz_cursor *cursor, void *out, size_t count) {
    size_t avail = cursor->pos < cursor->size ? cursor->size - cursor->pos : 0;
    size_t copy = avail < count ? avail : count;
    memset(out, 0, count);
    if (copy > 0) memcpy(out, cursor->data + cursor->pos, copy);
    cursor->pos += copy;
}

static void fold_stored_one(chan_watch_fuzz_cursor *cursor, uint8_t tag) {
    unsigned char buf[sizeof(editorial_channel_desc) + CHAN_WATCH_FUZZ_MAX_TAIL];
    uint16_t kinds[12] = {
        CHANNELS_WATCH_CONFIG, CHANNELS_WATCH_STARTED, CHANNELS_CONFIRMED,
        CHANNELS_GONE, CHANNELS_REJECTED_AFTER, CHANNELS_WATCH_UNTIL_SET,
        CHANNELS_ALERT, CHANNELS_STARTED, CHANNELS_ENDED,
        CHAN_WATCH_BENCH_PUB_LIVE_KIND, CHAN_WATCH_BENCH_PUB_FAILED_KIND, CHAN_WATCH_BENCH_CHANNEL_DESC_KIND,
    };
    uint32_t sizes[12] = {
        sizeof(channels_watch_config), sizeof(channels_watch_started), sizeof(channels_confirmed),
        sizeof(channels_gone), sizeof(channels_rejected_after), sizeof(channels_watch_until_set),
        sizeof(channels_alert), sizeof(channels_started), sizeof(channels_ended),
        sizeof(editorial_pub_live), sizeof(editorial_pub_failed), sizeof(editorial_channel_desc),
    };
    uint8_t slot = (uint8_t)(tag % 12);
    uint32_t extra = 0;
    if (slot == 2 || slot == 4 || slot == 9) extra = (uint32_t)(take_byte(cursor) % 129);
    take_bytes(cursor, buf, sizes[slot] + extra);
    (void)chan_watch_bench_fold(kinds[slot], buf, sizes[slot] + extra);
}

static void drive_step(chan_watch_fuzz_cursor *cursor, uint8_t tag) {
    uint8_t choice = (uint8_t)(tag % 7);
    if (choice == 0) {
        (void)chan_watch_bench_add_channel((uint8_t)(take_byte(cursor) % 18), (uint8_t)(take_byte(cursor) % 10),
                                      (uint8_t)(take_byte(cursor) % 5), (uint8_t)(take_byte(cursor) % 6));
    } else if (choice == 1) {
        (void)chan_watch_bench_pub_live(take_u32(cursor), (uint8_t)(take_byte(cursor) % 18),
                                   (int64_t)take_u32(cursor), "fz");
    } else if (choice == 2) {
        (void)chan_watch_bench_tick(take_byte(cursor));
    } else if (choice == 3) {
        outcall_done done;
        take_bytes(cursor, &done, sizeof done);
        (void)chan_watch_bench_answer(&done);
    } else if (choice == 4) {
        (void)chan_watch_bench_reactor_start(take_u32(cursor), take_u32(cursor),
                                        (uint8_t)(take_byte(cursor) % 18), (uint8_t)(take_byte(cursor) % 10));
    } else if (choice == 5) {
        (void)chan_watch_bench_reactor_end(take_u32(cursor), take_u32(cursor), (uint8_t)(take_byte(cursor) % 18));
    } else {
        (void)chan_watch_bench_start(take_u32(cursor));
    }
}

static void check_selectors(const chan_watch_book *book) {
    chan_watch_unwatched_entry list[8];
    uint8_t pub_id[CHANNELS_ID_BYTES];
    chan_watch_bench_make_id(pub_id, 1);
    (void)chan_watch_policy_of(book);
    (void)chan_watch_of_pub(book, pub_id);
    (void)chan_watch_need(book, INT64_MIN);
    (void)chan_watch_need(book, (int64_t)CHAN_WATCH_BENCH_BASE_TIME_S * 1000000);
    (void)chan_watch_unwatched_list(book, 0, list, 8);
    for (uint8_t channel = 0; channel <= 17; channel++) {
        (void)chan_watch_of_channel(book, channel);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    chan_watch_fuzz_cursor cursor = {.data = data, .size = size, .pos = 0};
    uint8_t stored_count;
    uint8_t step_count;
    if (!chan_watch_bench_open()) return 0;
    stored_count = (uint8_t)(take_byte(&cursor) % 12);
    for (uint8_t idx = 0; idx < stored_count && cursor.pos < cursor.size; idx++) {
        fold_stored_one(&cursor, take_byte(&cursor));
    }
    check_selectors(chan_watch_bench_book());
    step_count = (uint8_t)(take_byte(&cursor) % CHAN_WATCH_FUZZ_MAX_STEPS);
    for (uint8_t idx = 0; idx < step_count && cursor.pos < cursor.size; idx++) {
        drive_step(&cursor, take_byte(&cursor));
        check_selectors(chan_watch_bench_book());
    }
    return 0;
}
