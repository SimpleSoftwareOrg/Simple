#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

enum { FUZZ_MAX_STEPS = 48, FUZZ_MAX_TAIL = 128 };

typedef struct fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t pos;
} fuzz_cursor;

static uint8_t take_byte(fuzz_cursor *cursor) {
    if (cursor->pos >= cursor->size) return 0;
    return cursor->data[cursor->pos++];
}

static uint32_t take_u32(fuzz_cursor *cursor) {
    uint32_t value = 0;
    for (uint32_t shift = 0; shift < 32; shift += 8) {
        value |= (uint32_t)take_byte(cursor) << shift;
    }
    return value;
}

static void take_bytes(fuzz_cursor *cursor, void *out, size_t count) {
    size_t avail = cursor->pos < cursor->size ? cursor->size - cursor->pos : 0;
    size_t copy = avail < count ? avail : count;
    memset(out, 0, count);
    if (copy > 0) memcpy(out, cursor->data + cursor->pos, copy);
    cursor->pos += copy;
}

static void fold_stored_one(fuzz_cursor *cursor, uint8_t tag) {
    unsigned char buf[sizeof(editorial_channel_desc) + FUZZ_MAX_TAIL];
    uint16_t kinds[15] = {
        CHANNELS_SWITCH_SET, CHANNELS_STARTED, CHANNELS_ENDED,
        CHANNELS_CHECK_WANTED, CHANNELS_CHECK_RESULT, CHANNELS_ALERT,
        CHANNELS_CLOCK_TICK, CHANNELS_CLOCK_WAKE, EV_KIND_STARTED,
        BENCH_PUB_DUE_KIND, BENCH_CHANNEL_DESC_KIND, BENCH_CHANNEL_SET_KIND,
        CHANNELS_CAROUSEL_ITEM_READY, CHANNELS_QUOTA_READ, CHANNELS_QUOTA_FAILED,
    };
    uint32_t sizes[15] = {
        sizeof(channels_switch_set), sizeof(channels_started), sizeof(channels_ended),
        sizeof(channels_check_wanted), sizeof(channels_check_result), sizeof(channels_alert),
        sizeof(clock_tick), sizeof(clock_wake), sizeof(ev_started),
        sizeof(editorial_pub_due), sizeof(editorial_channel_desc), sizeof(editorial_channel_set),
        sizeof(channels_carousel_item_ready), sizeof(channels_quota_read), sizeof(channels_quota_failed),
    };
    uint8_t slot = (uint8_t)(tag % 15);
    uint32_t extra = 0;
    if (slot == 2 || slot == 4) extra = (uint32_t)(take_byte(cursor) % 129);
    else if (slot == 10 || slot == 11) extra = (uint32_t)(take_byte(cursor) % 33);
    else if (slot == 12) extra = (uint32_t)(take_byte(cursor) % 33);
    take_bytes(cursor, buf, sizes[slot] + extra);
    (void)chan_sync_bench_fold(kinds[slot], buf, sizes[slot] + extra);
}

static void fuzz_answer_flying(fuzz_cursor *cursor) {
    const chan_sync_book *book = chan_sync_bench_book();
    for (uint8_t channel = 1; channel <= CHANNELS_CHANNELS_MAX; channel++) {
        const chan_sync_item *item = chan_sync_in_flight(book, channel);
        const chan_sync_channel *chan = chan_sync_channel_of(book, channel);
        channels_done_arg arg;
        outcall_done done;
        uint8_t pick;
        if (item == NULL || chan == NULL) continue;
        pick = (uint8_t)(take_byte(cursor) % 3);
        memset(&arg, 0, sizeof arg);
        arg.flags = CHANNELS_DONE_FLAG_EXCHANGED;
        if (item->operation == CHANNELS_OP_TOKEN_REFRESH && pick == 0) {
            arg.flags |= CHANNELS_DONE_FLAG_CAPTURED;
            done = bench_make_done(item->call, chan->service, item->operation, OUTCALL_OUTCOME_OK);
            done.http_status = 200;
        } else if (pick == 1) {
            arg.flags |= CHANNELS_DONE_FLAG_REFRESH;
            done = bench_make_done(item->call, chan->service, item->operation, OUTCALL_OUTCOME_UNAUTHORIZED);
            done.http_status = 401;
        } else {
            done = bench_make_done(item->call, chan->service, item->operation, OUTCALL_OUTCOME_BAD_ANSWER);
        }
        done = bench_done_with_arg(&done, &arg);
        (void)bench_answer(&done);
        return;
    }
}

static void drive_step(fuzz_cursor *cursor, uint8_t tag) {
    uint8_t choice = (uint8_t)(tag % 7);
    if (choice == 0) {
        (void)bench_add_tokenless_channel((uint8_t)(take_byte(cursor) % 18), (uint8_t)(take_byte(cursor) % 10),
                                          (uint8_t)(take_byte(cursor) % 5), (uint16_t)take_byte(cursor));
    } else if (choice == 1) {
        (void)bench_set_switch((uint8_t)(take_byte(cursor) % 18), (uint8_t)(take_byte(cursor) % 3));
    } else if (choice == 2) {
        (void)bench_queue_pub(take_u32(cursor), (uint8_t)(take_byte(cursor) % 18), (uint8_t)(take_byte(cursor) % 4));
    } else if (choice == 3) {
        (void)bench_tick(take_byte(cursor));
    } else if (choice == 4) {
        outcall_done done;
        take_bytes(cursor, &done, sizeof done);
        (void)bench_answer(&done);
    } else if (choice == 5) {
        fuzz_answer_flying(cursor);
    } else {
        (void)chan_sync_bench_start(take_u32(cursor));
    }
}

static void check_selectors(const chan_sync_book *book) {
    int64_t ok_time = 0;
    chan_sync_failure fail;
    const char *remote = NULL;
    (void)chan_sync_need(book, INT64_MIN);
    (void)chan_sync_need(book, (int64_t)BENCH_BASE_TIME_S * 1000000);
    for (uint8_t channel = 0; channel <= 17; channel++) {
        (void)chan_sync_channel_of(book, channel);
        (void)chan_sync_switch_is_on(book, channel);
        (void)chan_sync_in_flight(book, channel);
        (void)chan_sync_last_success(book, channel, &ok_time);
        (void)chan_sync_last_success_remote(book, channel, &remote);
        (void)chan_sync_last_failure(book, channel, &fail);
        (void)chan_sync_waiting(book, channel);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_cursor cursor = {.data = data, .size = size, .pos = 0};
    uint8_t stored_count;
    uint8_t step_count;
    if (!chan_sync_bench_open()) return 0;
    stored_count = (uint8_t)(take_byte(&cursor) % 15);
    for (uint8_t idx = 0; idx < stored_count && cursor.pos < cursor.size; idx++) {
        fold_stored_one(&cursor, take_byte(&cursor));
    }
    check_selectors(chan_sync_bench_book());
    step_count = (uint8_t)(take_byte(&cursor) % FUZZ_MAX_STEPS);
    for (uint8_t idx = 0; idx < step_count && cursor.pos < cursor.size; idx++) {
        drive_step(&cursor, take_byte(&cursor));
        check_selectors(chan_sync_bench_book());
    }
    return 0;
}
