#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/src/chan_sync_glue.h"
#include "systems/posting/shared/posting_missed/posting_missed.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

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

void chan_sync_book_on_clock_tick(chan_sync_book *book, const ev_head *head, const clock_tick *event) {
    uint64_t step_s = 1u + (uint64_t)event->missed;
    (void)head;
    book->wake_s = 0;
    for (uint32_t index = 0; index < CHANNELS_CHANNELS_MAX; index++) {
        chan_sync_channel *chan = &book->channels[index];
        tick_timer(&chan->wait_s, &chan->fresh, step_s);
        tick_room_hold(chan, step_s);
        chan_sync_key_tick(chan, step_s);
        if (chan->wait_s == 0) chan->wait_is_quota = 0;
    }
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        chan_sync_item *item = &book->items[index];
        if (item->phase == CHAN_PHASE_FREE) continue;
        tick_timer(&item->wait_s, &item->fresh, step_s);
    }
}

void chan_sync_book_on_store_seen(chan_sync_book *book, const ev_head *head, const channels_store_seen *event) {
    (void)head;
    if (channels_store_seen_valid(event)) chan_sync_key_on_store(book, event);
}

void chan_sync_book_on_account(chan_sync_book *book, const ev_head *head, const editorial_channel_account *event) {
    (void)head;
    if (valid_channel(event->channel)) book->channels[event->channel - 1].is_test = event->account == EDITORIAL_ACCOUNT_TEST ? 1 : 0;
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

static bool is_flying(const chan_sync_item *item) {
    return (item->phase == CHAN_PHASE_IN_FLIGHT || item->phase == CHAN_PHASE_CHECK_IN_FLIGHT) && valid_channel(item->channel);
}

void chan_sync_book_on_outcall_go(chan_sync_book *book, const ev_head *head, const outcall_go *event) {
    (void)head;
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        chan_sync_item *item = &book->items[index];
        if (is_flying(item) && item->call == event->call && item->operation == event->operation) item->has_left = 1;
    }
}

bool chan_sync_ends_at_start(const chan_sync_item *item) {
    return is_flying(item) && item->has_left != 0;
}

void chan_sync_book_on_rt_started(chan_sync_book *book, const ev_head *head, const ev_started *event) {
    (void)event;
    book->wake_s = 0;
    book->store_runs = 0;
    for (uint32_t index = 0; index < CHANNELS_CHANNELS_MAX; index++) {
        book->channels[index].token_use_s = 0;
        if (chan_sync_look_asks(&book->channels[index])) book->channels[index].refresh_pending = 0;
    }
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        chan_sync_item *item = &book->items[index];
        if (chan_sync_ends_at_start(item)) restart_one_item(book, item, posting_media_time_utc(head->time_us));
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
    item->step = chan_sync_send_step(chan->service);
}

void chan_sync_book_on_pub_due(chan_sync_book *book, const ev_head *head, const editorial_pub_due *event) {
    uint32_t index;
    (void)head;
    if (event->mode != EDITORIAL_MODE_API || !valid_channel(event->channel)) {
        if (book->ignored < UINT32_MAX) book->ignored++;
        return;
    }
    if (event->due_utc == 0 || chan_sync_find_by_pub(book, event->pub_id) < CHAN_SYNC_QUEUE_CAP) return;
    index = chan_sync_find_place(book, event->channel, CHAN_NO_ROOM_SEND);
    if (index == CHAN_SYNC_QUEUE_CAP) {
        chan_sync_note_no_room(book, event->channel, CHAN_NO_ROOM_SEND);
        return;
    }
    fill_due_item(book, &book->items[index], event);
}

static void set_mode(chan_sync_book *book, uint8_t channel, uint8_t said) {
    chan_sync_channel *chan = &book->channels[channel - 1];
    chan->mode_said = said;
    chan->mode = posting_channel_mode_of(said);
    if (!posting_channel_mode_hands_over(chan->mode)) return;
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        chan_sync_item *item = &book->items[index];
        if (item->channel == channel && item->phase != CHAN_PHASE_FREE) item->is_for_a_hand = 1;
    }
}

static uint16_t flags_of(uint8_t service, uint16_t said) {
    const uint16_t others = said & (EDITORIAL_CHAN_FLAGS_ALL & ~EDITORIAL_CHAN_TWO_STEP);
    return chan_sync_send_step(service) == CHANNELS_STEP_CONTAINER ? others | EDITORIAL_CHAN_TWO_STEP : others;
}

void chan_sync_book_on_channel_desc(chan_sync_book *book, const ev_head *head, const editorial_channel_desc *event) {
    (void)head;
    if (!valid_channel(event->channel) || event->mode < EDITORIAL_MODE_API || event->mode > EDITORIAL_MODE_DESK) return;
    if (event->service > CHANNELS_SERVICES_MAX || event->outcome_class > EDITORIAL_CLASS_DESK) return;
    chan_sync_channel *chan = &book->channels[event->channel - 1];
    if (chan_sync_setting_shuts(chan, event->mode, event->enabled, event->service)) chan->switch_on = 0;
    chan->channel = event->channel;
    chan->has_desc = 1;
    set_mode(book, event->channel, posting_channel_mode_by_descriptor(chan->mode_said, event->mode));
    chan->outcome_class = event->outcome_class;
    chan->service = posting_channel_mode_service(chan->service, event->mode, event->service);
    chan->enabled = event->enabled <= 1 ? event->enabled : 0;
    chan->flags = flags_of(chan->service, event->flags);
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
    if (chan_sync_setting_shuts(chan, event->mode, event->enabled, chan->service)) chan->switch_on = 0;
    chan->channel = event->channel;
    chan->enabled = event->enabled <= 1 ? event->enabled : 0;
    set_mode(book, event->channel, posting_channel_mode_by_setting(chan->mode_said, event->mode));
}

void chan_sync_book_on_picture_wanted(chan_sync_book *book, const ev_head *head, const channels_picture_wanted *event) {
    if (event->channel < 1 || event->channel > CHANNELS_CHANNELS_MAX) return;
    chan_sync_picture_on_wanted(&book->pictures[event->channel - 1], head, event);
}

void chan_sync_book_on_picture_said(chan_sync_book *book, const ev_head *head, const channels_picture_said *event) {
    if (event->channel < 1 || event->channel > CHANNELS_CHANNELS_MAX) return;
    chan_sync_picture_on_said(&book->pictures[event->channel - 1], head, event);
}
