#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/src/chan_sync_glue.h"

static const uint32_t no_need = UINT32_MAX;

const clockwake_probe chan_sync_clock_probe = {
    .selector = "channels.sync", .wake_offset = offsetof(chan_sync_book, wake_s), .need = chan_sync_need_view};

static uint32_t least(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

clockwake_need chan_sync_need(const chan_sync_book *book, int64_t time_us) {
    clockwake_need need = {.seconds = 0, .data_time = false};
    clockwake_need ready_need = {.seconds = 1, .data_time = false};
    uint32_t found = no_need;
    bool ready = false;
    int64_t now_utc = time_us == INT64_MIN ? 0 : posting_media_time_utc(time_us);
    if (book == NULL) return need;
    for (uint8_t channel = 1; channel <= CHANNELS_CHANNELS_MAX; channel++) {
        found = least(found, chan_sync_channel_need(book, channel, now_utc, &ready));
        found = least(found, chan_sync_room_need(book, channel, &ready));
    }
    if (found != no_need) need.seconds = found;
    if (!ready) return need;
    if (time_us == INT64_MIN) ready_need = (clockwake_need){.seconds = CLOCKWAKE_UNKNOWN_S, .data_time = true};
    return clockwake_least(need, ready_need);
}

clockwake_need chan_sync_need_view(const ev_view *view, int64_t time_us) {
    return chan_sync_need(chan_sync_read_book(view), time_us);
}

static chan_sync_after *scratch_of(ev_out *out) {
    uint32_t bytes = 0;
    chan_sync_after *after = ev_scratch(out, &bytes);
    if (after == NULL || bytes < sizeof *after) return NULL;
    return after;
}

chan_sync_after *chan_sync_begin(const ev_view *view, const ev_head *head, ev_out *out) {
    chan_sync_after *after = scratch_of(out);
    const chan_sync_book *book = chan_sync_read_book(view);
    if (after == NULL) return NULL;
    after->begun = false;
    after->refused_late = false;
    if (book == NULL) return NULL;
    memcpy(&after->book, book, sizeof after->book);
    after->content = chan_sync_read_content(view);
    after->head = *head;
    after->begun = true;
    return after;
}

chan_sync_after *chan_sync_after_of(ev_out *out) {
    chan_sync_after *after = scratch_of(out);
    return after != NULL && after->begun ? after : NULL;
}

void chan_sync_wake_after_step(ev_out *out) {
    chan_sync_after *after = chan_sync_after_of(out);
    if (after == NULL) return;
    clockwake_need need = chan_sync_need(&after->book, after->head.time_us);
    (void)clockwake_after_step(out, CHANNELS_CLOCK_WAKE, need, after->book.wake_s);
}

void chan_sync_wake_after_tick(ev_out *out, const clock_tick *tick) {
    chan_sync_after *after = chan_sync_after_of(out);
    if (after == NULL) return;
    clockwake_need need = chan_sync_need(&after->book, after->head.time_us);
    (void)clockwake_after_tick(out, CHANNELS_CLOCK_WAKE, need, tick);
}

void chan_sync_wake_after_start(ev_out *out) {
    chan_sync_after *after = chan_sync_after_of(out);
    if (after == NULL) return;
    clockwake_need need = chan_sync_need(&after->book, after->head.time_us);
    (void)clockwake_after_start(out, CHANNELS_CLOCK_WAKE, need);
}
