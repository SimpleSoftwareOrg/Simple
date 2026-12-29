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

static uint32_t count_wait(uint32_t left_s, uint8_t fresh) {
    return fresh != 0 && left_s > 0 ? 1 : left_s;
}

static bool refresh_pending_ready(const chan_sync_channel *chan, bool *ready) {
    if (!chan_sync_refresh_due(chan)) return false;
    *ready = true;
    return true;
}

static uint32_t picture_need(const chan_sync_book *book, const chan_sync_item *item, int64_t now_utc) {
    if (!chan_sync_is_send(item) || (book->channels[item->channel - 1].flags & EDITORIAL_CHAN_ASKS_PICTURE) == 0) return 0;
    return chan_sync_picture_hold_s(book, item->channel, now_utc * INT64_C(1000000));
}

static uint32_t item_need(const chan_sync_book *book, const chan_sync_item *item, int64_t now_utc) {
    const chan_sync_channel *chan = &book->channels[item->channel - 1];
    uint32_t wait_s = count_wait(item->wait_s, item->fresh);
    uint32_t gap_s = 0;
    if (item->phase == CHAN_PHASE_UNKNOWN_WAIT) return wait_s;
    if (item->phase != CHAN_PHASE_DUE || chan->switch_on == 0) return no_need;
    if (chan_sync_is_send(item) && !chan_sync_too_late(book, item, now_utc)) gap_s = chan_sync_gap_left(chan, now_utc);
    wait_s = wait_s > gap_s ? wait_s : gap_s;
    gap_s = picture_need(book, item, now_utc);
    return wait_s > gap_s ? wait_s : gap_s;
}

static uint32_t items_need(const chan_sync_book *book, uint8_t channel, int64_t now_utc, bool *ready) {
    const chan_sync_channel *chan = &book->channels[channel - 1];
    uint32_t found = no_need;
    uint32_t token_wait = chan_sync_token_wait(chan, now_utc);
    uint32_t chan_wait = count_wait(chan->wait_s, chan->fresh);
    chan_wait = chan_wait > token_wait ? chan_wait : token_wait;
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *item = &book->items[index];
        uint32_t wait;
        if (item->channel != channel) continue;
        wait = item_need(book, item, now_utc);
        if (wait == no_need) continue;
        wait = wait > chan_wait ? wait : chan_wait;
        if (wait == 0) *ready = true;
        else found = least(found, wait);
    }
    return found;
}

static uint32_t look_need(const chan_sync_channel *chan, int64_t now_utc, bool *ready) {
    uint32_t token_wait = chan_sync_token_wait(chan, now_utc);
    uint32_t wait_s = count_wait(chan->wait_s, chan->fresh);
    if (!chan_sync_look_asks(chan)) return no_need;
    wait_s = wait_s > token_wait ? wait_s : token_wait;
    if (wait_s != 0) return wait_s;
    *ready = true;
    return no_need;
}

static bool waits_for_refresh(const chan_sync_book *book, const chan_sync_channel *chan, int64_t now_utc) {
    if (!chan_sync_refresh_flying(book)) return false;
    return chan_sync_refresh_due(chan) || !chan_sync_token_held(chan, now_utc);
}

static uint32_t need_with_key(const chan_sync_book *book, uint8_t channel, int64_t now_utc, bool *ready) {
    const chan_sync_channel *chan = &book->channels[channel - 1];
    if (waits_for_refresh(book, chan, now_utc)) return no_need;
    if (refresh_pending_ready(chan, ready)) return 0;
    if (!chan_sync_chan_usable(chan)) return no_need;
    return least(look_need(chan, now_utc, ready), items_need(book, channel, now_utc, ready));
}

static uint32_t need_behind_key(const chan_sync_book *book, uint8_t channel, int64_t now_utc, bool *ready) {
    const uint32_t left_s = book->channels[channel - 1].key_left_s;
    bool open = false;
    uint32_t found = need_with_key(book, channel, now_utc, &open);
    if (!chan_sync_key_holds(&book->channels[channel - 1])) {
        if (open) *ready = true;
        return found;
    }
    if (open) return left_s;
    return found == no_need || found > left_s ? found : left_s;
}

static uint32_t channel_need(const chan_sync_book *book, uint8_t channel, int64_t now_utc, bool *ready) {
    const chan_sync_channel *chan = &book->channels[channel - 1];
    if (chan_sync_chan_flying(book, channel)) return no_need;
    if (chan_sync_pick_waiting(book, channel) != CHAN_SYNC_QUEUE_CAP) {
        *ready = true;
        return no_need;
    }
    return chan_sync_is_by_hand(chan) ? no_need : need_behind_key(book, channel, now_utc, ready);
}

clockwake_need chan_sync_need(const chan_sync_book *book, int64_t time_us) {
    clockwake_need need = {.seconds = 0, .data_time = false};
    clockwake_need ready_need = {.seconds = 1, .data_time = false};
    uint32_t found = no_need;
    bool ready = false;
    int64_t now_utc = time_us == INT64_MIN ? 0 : posting_media_time_utc(time_us);
    if (book == NULL) return need;
    for (uint8_t channel = 1; channel <= CHANNELS_CHANNELS_MAX; channel++) {
        found = least(found, channel_need(book, channel, now_utc, &ready));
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
