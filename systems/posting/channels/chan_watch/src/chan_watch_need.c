#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_watch/src/chan_watch_glue.h"

static const uint32_t chan_watch_no_need = UINT32_MAX;

const clockwake_probe chan_watch_clock_probe = {
    .selector = "channels.watch", .wake_offset = offsetof(chan_watch_book, wake_s), .need = chan_watch_need_view};

static uint32_t least_need(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

static uint32_t count_wait(uint32_t left_s, uint8_t fresh) {
    return fresh != 0 && left_s > 0 ? 1 : left_s;
}

static uint32_t channel_need(const chan_watch_book *book, uint8_t channel, bool *ready) {
    const chan_watch_channel *chan = &book->channels[channel - 1];
    uint32_t found = chan_watch_no_need;
    uint32_t chan_wait;
    if (!chan_watch_chan_watchable(chan) || chan->reactor_flying != 0) return chan_watch_no_need;
    if (chan_watch_chan_flying(book, channel)) return chan_watch_no_need;
    chan_wait = count_wait(chan->wait_s, chan->fresh);
    for (uint32_t index = 0; index < CHAN_WATCH_CAP; index++) {
        const chan_watch_item *item = &book->items[index];
        if (item->channel != channel || !chan_watch_item_active(item) || item->flying != 0) continue;
        uint32_t item_wait = count_wait(item->wait_s, item->fresh);
        uint32_t wait = item_wait > chan_wait ? item_wait : chan_wait;
        if (wait == 0) *ready = true;
        else found = least_need(found, wait);
    }
    return found;
}

clockwake_need chan_watch_need(const chan_watch_book *book, int64_t time_us) {
    clockwake_need need = {.seconds = 0, .data_time = false};
    clockwake_need ready_need = {.seconds = 1, .data_time = false};
    uint32_t found = chan_watch_no_need;
    bool ready = false;
    if (book == NULL) return need;
    for (uint8_t channel = 1; channel <= CHANNELS_CHANNELS_MAX; channel++) {
        found = least_need(found, channel_need(book, channel, &ready));
    }
    if (found != chan_watch_no_need) need.seconds = found;
    if (!ready) return need;
    if (time_us == INT64_MIN) ready_need = (clockwake_need){.seconds = CLOCKWAKE_UNKNOWN_S, .data_time = true};
    return clockwake_least(need, ready_need);
}

clockwake_need chan_watch_need_view(const ev_view *view, int64_t time_us) {
    return chan_watch_need(chan_watch_read_book(view), time_us);
}

static chan_watch_after *scratch_of(ev_out *out) {
    uint32_t bytes = 0;
    chan_watch_after *after = ev_scratch(out, &bytes);
    if (after == NULL || bytes < sizeof *after) return NULL;
    return after;
}

chan_watch_after *chan_watch_begin(const ev_view *view, const ev_head *head, ev_out *out) {
    chan_watch_after *after = scratch_of(out);
    const chan_watch_book *book = chan_watch_read_book(view);
    if (after == NULL) return NULL;
    after->begun = false;
    if (book == NULL) return NULL;
    memcpy(&after->book, book, sizeof after->book);
    after->head = *head;
    after->begun = true;
    return after;
}

chan_watch_after *chan_watch_after_of(ev_out *out) {
    chan_watch_after *after = scratch_of(out);
    return after != NULL && after->begun ? after : NULL;
}

void chan_watch_wake_after_step(ev_out *out) {
    chan_watch_after *after = chan_watch_after_of(out);
    if (after == NULL) return;
    clockwake_need need = chan_watch_need(&after->book, after->head.time_us);
    (void)clockwake_after_step(out, CHANNELS_CLOCK_WAKE, need, after->book.wake_s);
}

void chan_watch_wake_after_tick(ev_out *out, const clock_tick *tick) {
    chan_watch_after *after = chan_watch_after_of(out);
    if (after == NULL) return;
    clockwake_need need = chan_watch_need(&after->book, after->head.time_us);
    (void)clockwake_after_tick(out, CHANNELS_CLOCK_WAKE, need, tick);
}

void chan_watch_wake_after_start(ev_out *out) {
    chan_watch_after *after = chan_watch_after_of(out);
    if (after == NULL) return;
    clockwake_need need = chan_watch_need(&after->book, after->head.time_us);
    (void)clockwake_after_start(out, CHANNELS_CLOCK_WAKE, need);
}
