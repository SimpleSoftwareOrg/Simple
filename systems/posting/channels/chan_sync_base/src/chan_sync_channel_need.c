#include <stdint.h>

#include "lib/base/core/units.h"
#include "systems/posting/channels/chan_sync_base/chan_sync_base.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"

static const uint32_t no_need = UINT32_MAX;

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
    if (!chan_sync_is_send(item) || (book->channels[item->channel - 1].flags & CHAN_SYNC_ASKS_PICTURE) == 0) return 0;
    return chan_sync_picture_hold_s(book, item->channel, now_utc * CORE_MICROS_PER_SECOND);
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

static uint32_t seconds_past(int64_t last_utc, int64_t now_utc) {
    uint64_t left_s;
    if (last_utc < now_utc) return 0;
    left_s = (uint64_t)last_utc - (uint64_t)now_utc;
    return left_s >= no_need - 1u ? no_need : (left_s & UINT32_MAX) + 1u;
}

static uint32_t late_need(const chan_sync_book *book, uint8_t channel, int64_t now_utc) {
    uint32_t found = no_need;
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *item = &book->items[index];
        if (item->channel != channel || item->phase != CHAN_PHASE_DUE || !chan_sync_is_send(item) || item->due_utc <= 0) continue;
        found = least(found, seconds_past(posting_missed_last(item->due_utc, book->missed_limit_s), now_utc));
    }
    return found;
}

static uint32_t need_until_late(const chan_sync_book *book, uint8_t channel, int64_t now_utc, bool *ready) {
    const chan_sync_channel *chan = &book->channels[channel - 1];
    uint32_t found = no_need;
    if (chan_sync_chan_usable(chan) && chan->switch_on != 0) found = late_need(book, channel, now_utc);
    if (found != 0) return found;
    *ready = true;
    return no_need;
}

static uint32_t need_behind_key(const chan_sync_book *book, uint8_t channel, int64_t now_utc, bool *ready) {
    const uint32_t left_s = book->channels[channel - 1].key_left_s;
    bool open = false;
    uint32_t found = need_with_key(book, channel, now_utc, &open);
    if (!chan_sync_key_holds(&book->channels[channel - 1])) {
        if (open) *ready = true;
        return found;
    }
    if (open || (found != no_need && found < left_s)) found = left_s;
    return least(found, need_until_late(book, channel, now_utc, ready));
}

uint32_t chan_sync_channel_need(const chan_sync_book *book, uint8_t channel, int64_t now_utc, bool *ready) {
    const chan_sync_channel *chan = &book->channels[channel - 1];
    if (chan_sync_chan_flying(book, channel)) return no_need;
    if (chan_sync_pick_waiting(book, channel) != CHAN_SYNC_QUEUE_CAP) {
        *ready = true;
        return no_need;
    }
    return chan_sync_is_by_hand(chan) ? no_need : need_behind_key(book, channel, now_utc, ready);
}
