#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync_base/chan_sync_base.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"

uint32_t chan_sync_backoff_s(uint32_t base_s, uint32_t cap_s, uint8_t count) {
    return posting_media_backoff_s(base_s, cap_s, count);
}

uint32_t chan_sync_next_call_of(const chan_sync_book *book) {
    uint32_t call = book->next_call;
    if (call == 0 || call == UINT32_MAX) return 1;
    return call + 1;
}

bool chan_sync_refresh_floor_ok(const chan_sync_channel *chan, int64_t now_utc) {
    if (chan == NULL) return false;
    if (chan->refresh_time_set == 0) return true;
    if (now_utc < chan->last_refresh_utc) return false;
    return now_utc - chan->last_refresh_utc >= CHAN_SYNC_REFRESH_FLOOR_S;
}

bool chan_sync_chan_flying(const chan_sync_book *book, uint8_t channel) {
    if (channel >= 1 && channel <= CHANNELS_CHANNELS_MAX && book->channels[channel - 1].quota.call != 0) return true;
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *item = &book->items[index];
        if (item->channel != channel) continue;
        if (item->phase == CHAN_PHASE_IN_FLIGHT || item->phase == CHAN_PHASE_CHECK_IN_FLIGHT) return true;
    }
    return false;
}

uint32_t chan_sync_find_by_pub(const chan_sync_book *book, const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *item = &book->items[index];
        if (item->phase == CHAN_PHASE_FREE) continue;
        if (memcmp(item->pub_id, pub_id, CHANNELS_ID_BYTES) == 0) return index;
    }
    return CHAN_SYNC_QUEUE_CAP;
}

bool chan_sync_is_send(const chan_sync_item *item) {
    return item->operation == CHANNELS_OP_SEND || item->operation == CHANNELS_OP_PUBLISH_STEP;
}

bool chan_sync_too_late(const chan_sync_book *book, const chan_sync_item *item, int64_t now_utc) {
    if (!chan_sync_is_send(item) || item->due_utc <= 0) return false;
    return posting_missed_is_late(item->due_utc, now_utc, book->missed_limit_s);
}

int64_t chan_sync_helps_until(const chan_sync_book *book, const chan_sync_item *item, int64_t event_start_utc) {
    int64_t until = INT64_MAX;
    int64_t limit = posting_missed_limit(book->missed_limit_s);
    if (item->due_utc > 0 && item->due_utc <= INT64_MAX - limit) until = item->due_utc + limit;
    if (event_start_utc > 0 && event_start_utc < until) until = event_start_utc;
    return until;
}

bool chan_sync_look_fits(int64_t until_utc, int64_t now_utc, uint32_t wait_s) {
    int64_t need = (int64_t)wait_s + CHAN_SYNC_PERSON_ROOM_S;
    if (now_utc >= until_utc) return true;
    return until_utc - need >= now_utc;
}

uint32_t chan_sync_gap_left(const chan_sync_channel *chan, int64_t now_utc) {
    uint32_t left = 0;
    int64_t gap = chan->min_gap_s;
    int64_t passed;
    if (chan->last_post_set == 0 || gap == 0 || now_utc <= 0) return 0;
    if (chan->last_post_utc > now_utc) return chan->last_post_utc - now_utc <= gap ? chan->min_gap_s : 0;
    passed = now_utc - chan->last_post_utc;
    if (passed >= gap) return 0;
    gap -= passed;
    memcpy(&left, &gap, sizeof left);
    return left;
}

uint32_t chan_sync_pick_check(const chan_sync_book *book, uint8_t channel) {
    uint32_t best = CHAN_SYNC_QUEUE_CAP;
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *item = &book->items[index];
        if (item->channel != channel || item->phase != CHAN_PHASE_UNKNOWN_WAIT) continue;
        if (item->wait_s != 0) continue;
        if (best == CHAN_SYNC_QUEUE_CAP || item->order < book->items[best].order) best = index;
    }
    return best;
}

uint32_t chan_sync_pick_late(const chan_sync_book *book, uint8_t channel, int64_t now_utc) {
    uint32_t best = CHAN_SYNC_QUEUE_CAP;
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *item = &book->items[index];
        if (item->channel != channel || item->phase != CHAN_PHASE_DUE || !chan_sync_too_late(book, item, now_utc)) continue;
        if (best == CHAN_SYNC_QUEUE_CAP || item->order < book->items[best].order) best = index;
    }
    return best;
}

uint32_t chan_sync_pick_waiting(const chan_sync_book *book, uint8_t channel) {
    uint32_t best = CHAN_SYNC_QUEUE_CAP;
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *item = &book->items[index];
        if (item->channel != channel || (item->phase != CHAN_PHASE_DUE && item->phase != CHAN_PHASE_UNKNOWN_WAIT)) continue;
        if (!chan_sync_is_for_a_hand(book, item)) continue;
        if (best == CHAN_SYNC_QUEUE_CAP || item->order < book->items[best].order) best = index;
    }
    return best;
}

static bool due_held_by_gap(const chan_sync_book *book, const chan_sync_item *item, int64_t now_utc) {
    if (!chan_sync_is_send(item) || chan_sync_too_late(book, item, now_utc)) return false;
    return chan_sync_gap_left(&book->channels[item->channel - 1], now_utc) > 0;
}

uint32_t chan_sync_pick_due(const chan_sync_book *book, uint8_t channel, int64_t now_utc) {
    uint32_t best = CHAN_SYNC_QUEUE_CAP;
    if (channel < 1 || channel > CHANNELS_CHANNELS_MAX) return best;
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *item = &book->items[index];
        if (item->channel != channel || item->phase != CHAN_PHASE_DUE || item->wait_s != 0) continue;
        if (due_held_by_gap(book, item, now_utc)) continue;
        if (best == CHAN_SYNC_QUEUE_CAP || item->order < book->items[best].order) best = index;
    }
    return best;
}
