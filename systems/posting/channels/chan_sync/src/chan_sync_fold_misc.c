#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/src/chan_sync_glue.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"

static bool valid_channel(uint8_t channel) {
    return channel >= 1 && channel <= CHANNELS_CHANNELS_MAX;
}

static void tick_timer(uint32_t *wait_s, uint8_t *fresh, uint64_t step_s) {
    if (*fresh != 0) {
        *fresh = 0;
        return;
    }
    *wait_s = posting_media_left_after(*wait_s, 0, step_s);
}

static void tick_room_hold(chan_sync_channel *chan, uint64_t step_s) {
    uint32_t left_s = posting_media_left_after(chan->room_hold_s, 0, step_s);
    chan->room_hold_s = 0;
    if (left_s <= CHAN_SYNC_ROOM_HOLD_S) memcpy(&chan->room_hold_s, &left_s, 1);
}

void chan_sync_book_on_check_wanted(chan_sync_book *book, const ev_head *head, const channels_check_wanted *event) {
    (void)head;
    if (!valid_channel(event->channel)) return;
    uint32_t index = chan_sync_find_by_pub(book, event->pub_id);
    if (index == CHAN_SYNC_QUEUE_CAP) return;
    chan_sync_item *item = &book->items[index];
    item->call = 0;
    item->phase = CHAN_PHASE_UNKNOWN_WAIT;
    item->wait_s = posting_media_clamp_wait(event->wait_s);
    item->fresh = item->wait_s > 0 ? 1 : 0;
    item->unknown_reason = event->reason <= CHANNELS_UNKNOWN_MAX ? event->reason : CHANNELS_UNKNOWN_RESTART;
    if (event->check_number == 0 || event->check_number > CHANNELS_CHECKS_MAX) return;
    item->checks_done = event->check_number;
    item->checks_done -= 1;
}

void chan_sync_book_on_check_result(chan_sync_book *book, const ev_head *head, const channels_check_result *event,
                                 ev_bytes tail) {
    (void)head;
    (void)tail;
    if (!valid_channel(event->channel)) return;
    uint32_t index = chan_sync_find_by_pub(book, event->pub_id);
    if (index == CHAN_SYNC_QUEUE_CAP) return;
    chan_sync_item *item = &book->items[index];
    if (event->check_number > item->checks_done && event->check_number <= CHANNELS_CHECKS_MAX) {
        item->checks_done = event->check_number;
    }
    if (event->verdict == CHANNELS_CHECK_ABSENT) {
        item->phase = CHAN_PHASE_DUE;
        item->call = 0;
        item->wait_s = 0;
        item->fresh = 0;
        item->checks_done = 0;
        item->unknown_reason = 0;
        item->operation = item->step == CHANNELS_STEP_PUBLISH ? CHANNELS_OP_PUBLISH_STEP : CHANNELS_OP_SEND;
    }
}

void chan_sync_book_on_alert(chan_sync_book *book, const ev_head *head, const channels_alert *event) {
    (void)head;
    if (!valid_channel(event->channel)) return;
    chan_sync_channel *chan = &book->channels[event->channel - 1];
    if (event->stopped != 0) {
        chan->halted = 1;
        chan->halt_reason = event->reason <= CHANNELS_ALERT_MAX ? event->reason : CHANNELS_ALERT_REPEATED_FAILURE;
    }
    if (event->reason == CHANNELS_ALERT_UNKNOWN_GAVE_UP) {
        uint32_t index = chan_sync_find_by_pub(book, event->pub_id);
        if (index < CHAN_SYNC_QUEUE_CAP) memset(&book->items[index], 0, sizeof book->items[index]);
    }
}

void chan_sync_book_on_clock_tick(chan_sync_book *book, const ev_head *head, const clock_tick *event) {
    uint64_t step_s = 1u + (uint64_t)event->missed;
    (void)head;
    book->wake_s = 0;
    for (uint32_t index = 0; index < CHANNELS_CHANNELS_MAX; index++) {
        chan_sync_channel *chan = &book->channels[index];
        tick_timer(&chan->wait_s, &chan->fresh, step_s);
        tick_room_hold(chan, step_s);
        if (chan->wait_s == 0) chan->wait_is_quota = 0;
    }
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        chan_sync_item *item = &book->items[index];
        if (item->phase == CHAN_PHASE_FREE) continue;
        tick_timer(&item->wait_s, &item->fresh, step_s);
    }
}

void chan_sync_book_on_clock_wake(chan_sync_book *book, const ev_head *head, const clock_wake *event) {
    (void)head;
    book->wake_s = clockwake_fold(book->wake_s, event);
}

static void restart_fail_note(chan_sync_channel *chan, int64_t time_utc) {
    chan->last_fail_utc = time_utc;
    chan->last_fail_set = 1;
    chan->last_fail_result = CHANNELS_RESULT_UNKNOWN;
    chan->last_fail_outcome = OUTCALL_OUTCOME_UNKNOWN;
    chan->last_fail_status = 0;
}

static void restart_refresh_item(chan_sync_channel *chan, chan_sync_item *item) {
    if (chan_sync_takes_token(chan->service)) {
        chan->halted = 0;
        chan->halt_reason = 0;
    } else if (chan->halted == 0) {
        chan->halted = 1;
        chan->halt_reason = CHANNELS_ALERT_AUTH_EXPIRED;
    }
    chan->refresh_pending = 0;
    memset(item, 0, sizeof *item);
}

static bool restart_check_allowed(const chan_sync_channel *chan, const chan_sync_item *item) {
    if (item->operation == CHANNELS_OP_EDIT || item->operation == CHANNELS_OP_DELETE) return false;
    if (chan->outcome_class != EDITORIAL_CLASS_LISTING || item->checks_done >= CHAN_SYNC_CHECKS_MAX) return false;
    if ((chan->flags & EDITORIAL_CHAN_TWO_STEP) == 0) return true;
    return item->step == CHANNELS_STEP_PUBLISH || item->container_bytes > 0;
}

static void restart_follow_item(chan_sync_channel *chan, chan_sync_item *item) {
    if (item->operation == CHANNELS_OP_TOKEN_REFRESH) {
        restart_refresh_item(chan, item);
        return;
    }
    if (restart_check_allowed(chan, item)) {
        item->phase = CHAN_PHASE_UNKNOWN_WAIT;
        item->wait_s = chan_sync_backoff_s(CHAN_SYNC_CHECK_BASE_S, CHAN_SYNC_CHECK_CAP_S, item->checks_done);
        item->fresh = 1;
        return;
    }
    memset(item, 0, sizeof *item);
}

static void restart_one_item(chan_sync_book *book, chan_sync_item *item, int64_t time_utc) {
    chan_sync_channel *chan = &book->channels[item->channel - 1];
    restart_fail_note(chan, time_utc);
    item->call = 0;
    item->unknown_reason = CHANNELS_UNKNOWN_RESTART;
    restart_follow_item(chan, item);
}

void chan_sync_book_on_rt_started(chan_sync_book *book, const ev_head *head, const ev_started *event) {
    (void)event;
    book->wake_s = 0;
    for (uint32_t index = 0; index < CHANNELS_CHANNELS_MAX; index++) {
        book->channels[index].token_use_s = 0;
        if (chan_sync_look_asks(&book->channels[index])) book->channels[index].refresh_pending = 0;
    }
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        chan_sync_item *item = &book->items[index];
        bool flying = item->phase == CHAN_PHASE_IN_FLIGHT || item->phase == CHAN_PHASE_CHECK_IN_FLIGHT;
        if (!flying || !valid_channel(item->channel)) continue;
        restart_one_item(book, item, posting_media_time_utc(head->time_us));
    }
}

void chan_sync_note_no_room(chan_sync_book *book, uint8_t channel, uint8_t kind) {
    book->channels[channel - 1].no_room |= kind;
    if (book->dropped < UINT32_MAX) book->dropped++;
}

static void fill_due_item(chan_sync_book *book, chan_sync_item *item, const editorial_pub_due *event) {
    const chan_sync_channel *chan = &book->channels[event->channel - 1];
    memset(item, 0, sizeof *item);
    memcpy(item->pub_id, event->pub_id, CHANNELS_ID_BYTES);
    memcpy(item->post_id, event->post_id, CHANNELS_ID_BYTES);
    item->due_utc = event->due_utc;
    book->next_order += 1;
    item->order = book->next_order;
    item->revision = event->revision;
    item->attempt = event->attempt <= CHANNELS_ATTEMPTS_MAX ? event->attempt : 0;
    item->channel = event->channel;
    item->phase = CHAN_PHASE_DUE;
    item->stage = CHAN_STAGE_FIRST;
    item->operation = CHANNELS_OP_SEND;
    item->step = (chan->flags & EDITORIAL_CHAN_TWO_STEP) != 0 ? CHANNELS_STEP_CONTAINER : CHANNELS_STEP_SINGLE;
}

void chan_sync_book_on_pub_due(chan_sync_book *book, const ev_head *head, const editorial_pub_due *event) {
    uint8_t kind = event->due_utc == 0 ? CHAN_NO_ROOM_FOLLOW : CHAN_NO_ROOM_SEND;
    uint32_t index;
    (void)head;
    if (event->mode != EDITORIAL_MODE_API || !valid_channel(event->channel)) {
        if (book->ignored < UINT32_MAX) book->ignored++;
        return;
    }
    if (chan_sync_find_by_pub(book, event->pub_id) < CHAN_SYNC_QUEUE_CAP) return;
    index = chan_sync_find_place(book, event->channel, kind);
    if (index == CHAN_SYNC_QUEUE_CAP) {
        chan_sync_note_no_room(book, event->channel, kind);
        return;
    }
    fill_due_item(book, &book->items[index], event);
}

void chan_sync_book_on_channel_desc(chan_sync_book *book, const ev_head *head, const editorial_channel_desc *event) {
    (void)head;
    if (!valid_channel(event->channel) || event->mode < EDITORIAL_MODE_API || event->mode > EDITORIAL_MODE_DESK) return;
    if (event->service > CHANNELS_SERVICES_MAX || event->outcome_class > EDITORIAL_CLASS_DESK) return;
    chan_sync_channel *chan = &book->channels[event->channel - 1];
    chan->channel = event->channel;
    chan->has_desc = 1;
    chan->mode = event->mode;
    chan->outcome_class = event->outcome_class;
    chan->service = event->service;
    chan->enabled = event->enabled <= 1 ? event->enabled : 0;
    chan->flags = event->flags & EDITORIAL_CHAN_FLAGS_ALL;
    chan->min_gap_s = event->min_gap_s;
}

void chan_sync_book_on_missed_limit(chan_sync_book *book, const ev_head *head, const editorial_missed_limit_set *event) {
    (void)head;
    if (posting_missed_limit_valid(event->limit_s)) book->missed_limit_s = event->limit_s;
}

void chan_sync_book_on_channel_set(chan_sync_book *book, const ev_head *head, const editorial_channel_set *event) {
    (void)head;
    if (!valid_channel(event->channel) || event->mode < EDITORIAL_MODE_API || event->mode > EDITORIAL_MODE_DESK) return;
    chan_sync_channel *chan = &book->channels[event->channel - 1];
    chan->channel = event->channel;
    chan->enabled = event->enabled <= 1 ? event->enabled : 0;
    if (chan->has_desc == 0) chan->mode = event->mode;
}
