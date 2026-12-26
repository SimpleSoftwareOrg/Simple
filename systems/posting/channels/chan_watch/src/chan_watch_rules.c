#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_watch/src/chan_watch_glue.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

static const int64_t chan_watch_micros_per_s = 1000000;
static const int64_t chan_watch_seconds_per_day = 86400;

bool chan_watch_valid_channel(uint8_t channel) {
    return channel >= 1 && channel <= CHANNELS_CHANNELS_MAX;
}

bool chan_watch_chan_watchable(const chan_watch_channel *chan) {
    if (chan == NULL || chan->has_desc == 0) return false;
    if (posting_channel_mode_of(chan->mode_said) != EDITORIAL_MODE_API || chan->outcome_class != EDITORIAL_CLASS_LISTING) return false;
    if (chan->service < 1 || chan->service > CHANNELS_SERVICES_MAX) return false;
    return chan->enabled != 0;
}

bool chan_watch_chan_flying(const chan_watch_book *book, uint8_t channel) {
    for (uint32_t index = 0; index < CHAN_WATCH_CAP; index++) {
        const chan_watch_item *item = &book->items[index];
        if (item->channel == channel && item->flying != 0 && item->state != CHAN_WATCH_STATE_NONE) return true;
    }
    return false;
}

int64_t chan_watch_time_utc(const ev_head *head) {
    if (head == NULL || head->time_us == INT64_MIN) return 0;
    return head->time_us / chan_watch_micros_per_s;
}

int64_t chan_watch_span_end(int64_t live_utc, uint16_t watch_days) {
    int64_t span_s = (int64_t)watch_days * chan_watch_seconds_per_day;
    if (live_utc > INT64_MAX - span_s) return INT64_MAX;
    return live_utc + span_s;
}

uint32_t chan_watch_clamp_wait(uint32_t wait_s) {
    return wait_s > CHAN_WATCH_RATE_MAX_S ? CHAN_WATCH_RATE_MAX_S : wait_s;
}

uint32_t chan_watch_backoff_s(uint32_t base_s, uint32_t cap_s, uint8_t count) {
    uint32_t value = base_s;
    if (value == 0 || cap_s == 0) return 0;
    if (value >= cap_s) return cap_s;
    for (uint8_t step = 0; step < count; step++) {
        if (value >= cap_s / 2) return cap_s;
        value = value * 2;
    }
    return value > cap_s ? cap_s : value;
}

uint32_t chan_watch_left_after(uint32_t left_s, uint8_t fresh, uint64_t step_s) {
    uint32_t step = 0;
    if (fresh != 0) return left_s;
    if (step_s >= (uint64_t)left_s) return 0;
    memcpy(&step, &step_s, sizeof step);
    return left_s - step;
}

uint32_t chan_watch_next_call_of(const chan_watch_book *book) {
    uint32_t call = book->next_call;
    if (call < CHAN_WATCH_CALL_BASE || call == UINT32_MAX) return CHAN_WATCH_CALL_BASE + 1;
    return call + 1;
}

chan_watch_policy chan_watch_policy_of(const chan_watch_book *book) {
    chan_watch_policy fallback = {
        .first_delay_s = CHAN_WATCH_DEFAULT_FIRST_DELAY_S,
        .repeat_s = CHAN_WATCH_DEFAULT_REPEAT_S,
        .watch_days = CHAN_WATCH_DEFAULT_DAYS,
        .reserved = 0};
    if (book == NULL || book->policy_set == 0) return fallback;
    if (book->policy.first_delay_s < CHAN_WATCH_MIN_FIRST_DELAY_S ||
        book->policy.first_delay_s > CHAN_WATCH_MAX_FIRST_DELAY_S) {
        return fallback;
    }
    if (book->policy.repeat_s < CHAN_WATCH_MIN_REPEAT_S || book->policy.repeat_s > CHAN_WATCH_MAX_REPEAT_S) {
        return fallback;
    }
    if (book->policy.watch_days < CHAN_WATCH_MIN_DAYS || book->policy.watch_days > CHAN_WATCH_MAX_DAYS) {
        return fallback;
    }
    return book->policy;
}

uint32_t chan_watch_find_item(const chan_watch_book *book, const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    for (uint32_t index = 0; index < CHAN_WATCH_CAP; index++) {
        if (book->items[index].state == CHAN_WATCH_STATE_NONE) continue;
        if (memcmp(book->items[index].pub_id, pub_id, CHANNELS_ID_BYTES) == 0) return index;
    }
    return CHAN_WATCH_CAP;
}

uint32_t chan_watch_find_unwatched(const chan_watch_book *book, const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    for (uint32_t index = 0; index < CHAN_WATCH_UNWATCHED_CAP; index++) {
        if (book->unwatched[index].used == 0) continue;
        if (memcmp(book->unwatched[index].pub_id, pub_id, CHANNELS_ID_BYTES) == 0) return index;
    }
    return CHAN_WATCH_UNWATCHED_CAP;
}

uint32_t chan_watch_find_link(const chan_watch_book *book, const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    for (uint32_t index = 0; index < CHAN_WATCH_LINK_CAP; index++) {
        if (book->links[index].used == 0) continue;
        if (memcmp(book->links[index].pub_id, pub_id, CHANNELS_ID_BYTES) == 0) return index;
    }
    return CHAN_WATCH_LINK_CAP;
}

bool chan_watch_is_channel_answer(const outcall_done *event) {
    if (event->call == 0 || event->service < 1 || event->service > CHANNELS_SERVICES_MAX) return false;
    return event->operation > CHANNELS_OP_NONE && event->operation <= CHANNELS_OP_MAX;
}

uint32_t chan_watch_find_flying_for_done(const chan_watch_book *book, const outcall_done *event) {
    if (!chan_watch_is_channel_answer(event) || event->operation != CHANNELS_OP_CHECK) return CHAN_WATCH_CAP;
    for (uint32_t index = 0; index < CHAN_WATCH_CAP; index++) {
        const chan_watch_item *item = &book->items[index];
        if (item->state == CHAN_WATCH_STATE_NONE || item->flying == 0) continue;
        if (item->call == event->call && chan_watch_valid_channel(item->channel)) return index;
    }
    return CHAN_WATCH_CAP;
}

static bool confirmed_older(const chan_watch_item *cand, const chan_watch_item *best) {
    if (cand->confirmed_utc < best->confirmed_utc) return true;
    return cand->confirmed_utc == best->confirmed_utc && cand->order < best->order;
}

uint32_t chan_watch_alloc_item_slot(chan_watch_book *book) {
    uint32_t victim = CHAN_WATCH_CAP;
    for (uint32_t index = 0; index < CHAN_WATCH_CAP; index++) {
        if (book->items[index].state == CHAN_WATCH_STATE_NONE) return index;
        if (book->items[index].state != CHAN_WATCH_STATE_CONFIRMED || book->items[index].flying != 0) continue;
        if (victim == CHAN_WATCH_CAP || confirmed_older(&book->items[index], &book->items[victim])) victim = index;
    }
    if (victim < CHAN_WATCH_CAP) {
        if (book->evicted < UINT32_MAX) book->evicted += 1;
        return victim;
    }
    if (book->dropped < UINT32_MAX) book->dropped += 1;
    return CHAN_WATCH_CAP;
}

uint32_t chan_watch_alloc_unwatched_slot(chan_watch_book *book) {
    for (uint32_t index = 0; index < CHAN_WATCH_UNWATCHED_CAP; index++) {
        if (book->unwatched[index].used == 0) return index;
    }
    return CHAN_WATCH_UNWATCHED_CAP;
}

uint32_t chan_watch_alloc_link_slot(chan_watch_book *book) {
    for (uint32_t index = 0; index < CHAN_WATCH_LINK_CAP; index++) {
        if (book->links[index].used == 0) return index;
    }
    return CHAN_WATCH_LINK_CAP;
}

bool chan_watch_item_active(const chan_watch_item *item) {
    return item->state == CHAN_WATCH_STATE_WAITING || item->state == CHAN_WATCH_STATE_CONFIRMED;
}

bool chan_watch_item_expired(const chan_watch_item *item, int64_t now_utc, bool time_known) {
    return time_known && item->has_until != 0 && now_utc >= item->until_utc;
}

uint32_t chan_watch_pick_ready(const chan_watch_book *book, uint8_t channel) {
    uint32_t best = CHAN_WATCH_CAP;
    for (uint32_t index = 0; index < CHAN_WATCH_CAP; index++) {
        const chan_watch_item *item = &book->items[index];
        if (item->channel != channel || !chan_watch_item_active(item)) continue;
        if (item->flying != 0 || item->wait_s != 0) continue;
        if (best == CHAN_WATCH_CAP || item->order < book->items[best].order) best = index;
    }
    return best;
}

void chan_watch_copy_remote_id(chan_watch_item *item, const void *bytes, uint32_t len) {
    uint32_t clamped = len > CHANNELS_REMOTE_ID_MAX ? CHANNELS_REMOTE_ID_MAX : len;
    uint16_t count = 0;
    memcpy(&count, &clamped, sizeof count);
    memset(item->remote_id, 0, sizeof item->remote_id);
    if (count > 0 && bytes != NULL) memcpy(item->remote_id, bytes, count);
    item->remote_id_bytes = count;
}
