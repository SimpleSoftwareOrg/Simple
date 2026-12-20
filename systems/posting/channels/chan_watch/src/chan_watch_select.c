#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_watch/src/chan_watch_glue.h"

static uint32_t least_u32(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

static void fill_pub_from_item(const chan_watch_item *item, chan_watch_pub_view *result) {
    result->state = item->state;
    result->channel = item->channel;
    result->absent_count = item->absent_count;
    result->flying = item->flying;
    result->alert_sent = item->alert_sent;
    result->confirmed_utc = item->confirmed_utc;
    result->gone_utc = item->gone_utc;
    result->until_utc = item->until_utc;
    result->has_until = item->has_until;
    result->next_check_s = chan_watch_item_active(item) ? item->wait_s : 0;
    result->error_code = item->error_code;
}

chan_watch_pub_view chan_watch_of_pub(const chan_watch_book *book, const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    chan_watch_pub_view result;
    uint32_t index;
    memset(&result, 0, sizeof result);
    if (book == NULL || pub_id == NULL) return result;
    index = chan_watch_find_item(book, pub_id);
    if (index < CHAN_WATCH_CAP) {
        fill_pub_from_item(&book->items[index], &result);
        return result;
    }
    index = chan_watch_find_unwatched(book, pub_id);
    if (index < CHAN_WATCH_UNWATCHED_CAP) {
        result.state = CHAN_WATCH_STATE_UNWATCHED;
        result.channel = book->unwatched[index].channel;
        result.unwatched_reason = book->unwatched[index].reason;
    }
    return result;
}

static void count_item_for_channel(const chan_watch_item *item, uint32_t hold_s, chan_watch_channel_info *info) {
    info->total_watched += 1;
    if (item->flying != 0) info->watch_flying = 1;
    if (item->state == CHAN_WATCH_STATE_WAITING) info->waiting += 1;
    else if (item->state == CHAN_WATCH_STATE_CONFIRMED) info->confirmed += 1;
    else if (item->state == CHAN_WATCH_STATE_GONE) info->gone += 1;
    else if (item->state == CHAN_WATCH_STATE_REJECTED_AFTER) info->rejected_after += 1;
    if (chan_watch_item_active(item) && item->flying == 0) {
        uint32_t wait = item->wait_s > hold_s ? item->wait_s : hold_s;
        info->next_check_s = least_u32(info->next_check_s, wait);
    }
}

static uint32_t count_unwatched_for_channel(const chan_watch_book *book, uint8_t channel) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < CHAN_WATCH_UNWATCHED_CAP; index++) {
        if (book->unwatched[index].used != 0 && book->unwatched[index].channel == channel) count += 1;
    }
    return count;
}

chan_watch_channel_info chan_watch_of_channel(const chan_watch_book *book, uint8_t channel) {
    chan_watch_channel_info info;
    const chan_watch_channel *chan;
    memset(&info, 0, sizeof info);
    info.next_check_s = UINT32_MAX;
    if (book == NULL || !chan_watch_valid_channel(channel)) return info;
    chan = &book->channels[channel - 1];
    info.watchable = chan_watch_chan_watchable(chan) ? 1 : 0;
    info.outcome_class = chan->has_desc != 0 ? chan->outcome_class : CHAN_WATCH_REASON_NO_DESC;
    info.reactor_flying = chan->reactor_flying;
    info.hold_s = chan->wait_s;
    for (uint32_t index = 0; index < CHAN_WATCH_CAP; index++) {
        if (book->items[index].channel == channel && book->items[index].state != CHAN_WATCH_STATE_NONE) {
            count_item_for_channel(&book->items[index], chan->wait_s, &info);
        }
    }
    info.unwatched = count_unwatched_for_channel(book, channel);
    return info;
}

uint32_t chan_watch_unwatched_list(const chan_watch_book *book, uint8_t channel, chan_watch_unwatched_entry *out, uint32_t cap) {
    uint32_t written = 0;
    if (book == NULL || channel > CHANNELS_CHANNELS_MAX) return 0;
    for (uint32_t index = 0; index < CHAN_WATCH_UNWATCHED_CAP; index++) {
        const chan_watch_unwatched_slot *slot = &book->unwatched[index];
        if (slot->used == 0) continue;
        if (channel != 0 && slot->channel != channel) continue;
        if (out != NULL && written < cap) {
            memset(&out[written], 0, sizeof out[written]);
            memcpy(out[written].pub_id, slot->pub_id, CHANNELS_ID_BYTES);
            out[written].live_utc = slot->live_utc;
            out[written].channel = slot->channel;
            out[written].reason = slot->reason;
        }
        written += 1;
    }
    return written;
}
