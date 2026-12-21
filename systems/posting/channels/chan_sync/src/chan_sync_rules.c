#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/src/chan_sync_glue.h"

static const int64_t micros_per_s = 1000000;

uint32_t chan_sync_backoff_s(uint32_t base_s, uint32_t cap_s, uint8_t count) {
    uint32_t value = base_s;
    if (value == 0 || cap_s == 0) return 0;
    if (value >= cap_s) return cap_s;
    for (uint8_t step = 0; step < count; step++) {
        if (value >= cap_s / 2) return cap_s;
        value = value * 2;
    }
    return value > cap_s ? cap_s : value;
}

uint32_t chan_sync_left_after(uint32_t left_s, uint8_t fresh, uint64_t step_s) {
    uint32_t step = 0;
    if (fresh != 0) return left_s;
    if (step_s >= (uint64_t)left_s) return 0;
    memcpy(&step, &step_s, sizeof step);
    return left_s - step;
}

uint32_t chan_sync_next_call_of(const chan_sync_book *book) {
    uint32_t call = book->next_call;
    if (call == 0 || call == UINT32_MAX) return 1;
    return call + 1;
}

int64_t chan_sync_time_utc(const ev_head *head) {
    if (head == NULL || head->time_us == INT64_MIN) return 0;
    return head->time_us / micros_per_s;
}

uint32_t chan_sync_clamp_wait(uint32_t wait_s) {
    return wait_s > CHAN_SYNC_RATE_MAX_S ? CHAN_SYNC_RATE_MAX_S : wait_s;
}

bool chan_sync_chan_usable(const chan_sync_channel *chan) {
    if (chan == NULL || chan->has_desc == 0) return false;
    if (chan->mode != EDITORIAL_MODE_API) return false;
    if (chan->service < 1 || chan->service > CHANNELS_SERVICES_MAX) return false;
    return chan->enabled != 0 && chan->halted == 0;
}

bool chan_sync_refresh_due(const chan_sync_channel *chan) {
    if (chan == NULL || chan->has_desc == 0 || chan->mode != EDITORIAL_MODE_API) return false;
    if (chan->service < 1 || chan->service > CHANNELS_SERVICES_MAX) return false;
    return chan->halted != 0 && chan->refresh_pending != 0 && chan->refresh_used == 0;
}

bool chan_sync_refresh_floor_ok(const chan_sync_channel *chan, int64_t now_utc) {
    if (chan == NULL) return false;
    if (chan->refresh_time_set == 0) return true;
    if (now_utc < chan->last_refresh_utc) return false;
    return now_utc - chan->last_refresh_utc >= CHAN_SYNC_REFRESH_FLOOR_S;
}

bool chan_sync_chan_flying(const chan_sync_book *book, uint8_t channel) {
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

uint32_t chan_sync_find_by_call(const chan_sync_book *book, uint32_t call, uint8_t channel, uint16_t operation) {
    if (call == 0) return CHAN_SYNC_QUEUE_CAP;
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *item = &book->items[index];
        bool flying = item->phase == CHAN_PHASE_IN_FLIGHT || item->phase == CHAN_PHASE_CHECK_IN_FLIGHT;
        if (!flying) continue;
        if (item->call == call && item->channel == channel && item->operation == operation) return index;
    }
    return CHAN_SYNC_QUEUE_CAP;
}

uint32_t chan_sync_find_free(const chan_sync_book *book) {
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        if (book->items[index].phase == CHAN_PHASE_FREE) return index;
    }
    return CHAN_SYNC_QUEUE_CAP;
}

static uint32_t pick_oldest_in_phase(const chan_sync_book *book, uint8_t channel, uint8_t phase) {
    uint32_t best = CHAN_SYNC_QUEUE_CAP;
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *item = &book->items[index];
        if (item->channel != channel || item->phase != phase) continue;
        if (item->wait_s != 0) continue;
        if (best == CHAN_SYNC_QUEUE_CAP || item->order < book->items[best].order) best = index;
    }
    return best;
}

uint32_t chan_sync_pick_check(const chan_sync_book *book, uint8_t channel) {
    return pick_oldest_in_phase(book, channel, CHAN_PHASE_UNKNOWN_WAIT);
}

uint32_t chan_sync_pick_due(const chan_sync_book *book, uint8_t channel) {
    return pick_oldest_in_phase(book, channel, CHAN_PHASE_DUE);
}
