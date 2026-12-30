#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_watch/src/chan_watch_glue.h"

void chan_watch_book_on_watch_started(chan_watch_book *book, const ev_head *head, const channels_watch_started *event) {
    uint32_t index;
    (void)head;
    if (!chan_watch_valid_channel(event->channel) || event->operation != CHANNELS_OP_CHECK) return;
    if (event->call == 0 || event->service < 1 || event->service > CHANNELS_SERVICES_MAX) return;
    index = chan_watch_find_item(book, event->pub_id);
    if (index == CHAN_WATCH_CAP) return;
    book->items[index].flying = 1;
    book->items[index].call = event->call;
    book->items[index].wait_s = 0;
    book->items[index].fresh = 0;
    if (event->call >= book->next_call) book->next_call = event->call;
}

static void copy_checked_tail(chan_watch_item *item, uint16_t decl_bytes, ev_bytes tail) {
    if (decl_bytes == 0 || decl_bytes > CHANNELS_REMOTE_ID_MAX) return;
    if (decl_bytes > tail.len || tail.bytes == NULL) return;
    chan_watch_copy_remote_id(item, tail.bytes, decl_bytes);
}

void chan_watch_book_on_confirmed(chan_watch_book *book, const ev_head *head, const channels_confirmed *event, ev_bytes tail) {
    chan_watch_policy policy = chan_watch_policy_of(book);
    uint32_t index;
    (void)head;
    if (!chan_watch_valid_channel(event->channel)) return;
    index = chan_watch_find_item(book, event->pub_id);
    if (index == CHAN_WATCH_CAP) return;
    chan_watch_item *item = &book->items[index];
    item->state = CHAN_WATCH_STATE_CONFIRMED;
    item->owes_list = 0;
    item->confirmed_utc = event->confirmed_utc;
    item->absent_count = 0;
    item->error_count = 0;
    item->flying = 0;
    item->call = 0;
    item->wait_s = policy.repeat_s;
    item->fresh = 1;
    copy_checked_tail(item, event->remote_id_bytes, tail);
}

void chan_watch_book_on_gone(chan_watch_book *book, const ev_head *head, const channels_gone *event) {
    uint32_t index;
    (void)head;
    if (!chan_watch_valid_channel(event->channel)) return;
    index = chan_watch_find_item(book, event->pub_id);
    if (index == CHAN_WATCH_CAP) return;
    chan_watch_item *item = &book->items[index];
    item->state = CHAN_WATCH_STATE_GONE;
    item->owes_list = 0;
    item->gone_utc = event->gone_utc;
    item->absent_count = event->absent_count <= CHANNELS_CHECKS_MAX ? event->absent_count : CHAN_WATCH_ABSENT_THRESHOLD;
    item->flying = 0;
    item->call = 0;
    item->wait_s = 0;
    item->fresh = 0;
}

void chan_watch_book_on_rejected_after(chan_watch_book *book, const ev_head *head, const channels_rejected_after *event,
                                  ev_bytes tail) {
    uint32_t index;
    (void)head;
    if (!chan_watch_valid_channel(event->channel)) return;
    index = chan_watch_find_item(book, event->pub_id);
    if (index == CHAN_WATCH_CAP) return;
    chan_watch_item *item = &book->items[index];
    item->state = CHAN_WATCH_STATE_REJECTED_AFTER;
    item->owes_list = 0;
    item->gone_utc = event->rejected_utc;
    item->error_code = event->error_code;
    item->absent_count = 0;
    item->error_count = 0;
    item->flying = 0;
    item->call = 0;
    item->wait_s = 0;
    item->fresh = 0;
    copy_checked_tail(item, event->remote_id_bytes, tail);
}

static void tell_blind(chan_watch_book *book, uint8_t channel) {
    for (uint32_t index = 0; index < CHAN_WATCH_CAP; index++) {
        chan_watch_item *item = &book->items[index];
        if (item->channel != channel || !chan_watch_item_active(item)) continue;
        if (item->blind_looks < CHAN_WATCH_BLIND_LOOKS) item->blind_looks = CHAN_WATCH_BLIND_LOOKS;
    }
}

void chan_watch_book_on_alert(chan_watch_book *book, const ev_head *head, const channels_alert *event) {
    uint32_t index;
    (void)head;
    if (!chan_watch_valid_channel(event->channel)) return;
    if (event->reason == CHANNELS_ALERT_LOOK_FAILED) tell_blind(book, event->channel);
    index = chan_watch_find_item(book, event->pub_id);
    if (index == CHAN_WATCH_CAP) return;
    if (event->reason == CHANNELS_ALERT_NOT_SEEN) book->items[index].unseen_told = 1;
    if (event->reason != CHANNELS_ALERT_POST_GONE && event->reason != CHANNELS_ALERT_REJECTED_AFTER) return;
    book->items[index].alert_sent = 1;
}

void chan_watch_book_on_channels_started(chan_watch_book *book, const ev_head *head, const channels_started *event) {
    chan_watch_channel *chan;
    (void)head;
    if (!chan_watch_valid_channel(event->channel)) return;
    chan = &book->channels[event->channel - 1];
    chan->reactor_flying = 1;
    chan->reactor_call = event->call;
}

void chan_watch_book_on_channels_ended(chan_watch_book *book, const ev_head *head, const channels_ended *event) {
    chan_watch_channel *chan;
    (void)head;
    if (!chan_watch_valid_channel(event->channel)) return;
    chan = &book->channels[event->channel - 1];
    if (chan->reactor_call == 0 || event->call == 0 || chan->reactor_call == event->call) {
        chan->reactor_flying = 0;
        chan->reactor_call = 0;
    }
}

uint32_t chan_watch_reactor_of(const chan_watch_book *book, const outcall_done *event) {
    if (!chan_watch_is_channel_answer(event)) return CHANNELS_CHANNELS_MAX;
    for (uint32_t index = 0; index < CHANNELS_CHANNELS_MAX; index++) {
        const chan_watch_channel *chan = &book->channels[index];
        if (chan->reactor_flying != 0 && chan->reactor_call == event->call) return index;
    }
    return CHANNELS_CHANNELS_MAX;
}

void chan_watch_free_reactor(chan_watch_book *book, uint32_t index) {
    if (index >= CHANNELS_CHANNELS_MAX) return;
    book->channels[index].reactor_flying = 0;
    book->channels[index].reactor_call = 0;
}

void chan_watch_book_on_outcall_done(chan_watch_book *book, const ev_head *head, const outcall_done *event) {
    uint32_t index = chan_watch_find_flying_for_done(book, event);
    chan_watch_policy policy = chan_watch_policy_of(book);
    chan_watch_parsed_done parsed;
    if (index == CHAN_WATCH_CAP) {
        chan_watch_free_reactor(book, chan_watch_reactor_of(book, event));
        return;
    }
    chan_watch_classify_done(&policy, &book->items[index], event, &parsed);
    chan_watch_apply_done_to_book(book, head, event, &parsed);
}

static void tick_timer(uint32_t *wait_s, uint8_t *fresh, uint64_t step_s) {
    if (*fresh != 0) {
        *fresh = 0;
        return;
    }
    *wait_s = chan_watch_left_after(*wait_s, 0, step_s);
}

void chan_watch_book_on_clock_tick(chan_watch_book *book, const ev_head *head, const clock_tick *event) {
    uint64_t step_s = 1u + (uint64_t)event->missed;
    bool time_known = head != NULL && head->time_us != INT64_MIN;
    int64_t now_utc = chan_watch_time_utc(head);
    book->wake_s = 0;
    for (uint32_t index = 0; index < CHANNELS_CHANNELS_MAX; index++) {
        tick_timer(&book->channels[index].wait_s, &book->channels[index].fresh, step_s);
    }
    for (uint32_t index = 0; index < CHAN_WATCH_CAP; index++) {
        chan_watch_item *item = &book->items[index];
        if (item->state == CHAN_WATCH_STATE_NONE) continue;
        if (item->flying == 0 && chan_watch_item_expired(item, now_utc, time_known)) {
            memset(item, 0, sizeof *item);
            continue;
        }
        if (chan_watch_item_active(item)) tick_timer(&item->wait_s, &item->fresh, step_s);
    }
}

void chan_watch_book_on_clock_wake(chan_watch_book *book, const ev_head *head, const clock_wake *event) {
    (void)head;
    book->wake_s = clockwake_fold(book->wake_s, event);
}

void chan_watch_book_on_rt_started(chan_watch_book *book, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    book->wake_s = 0;
    for (uint32_t index = 0; index < CHANNELS_CHANNELS_MAX; index++) {
        book->channels[index].reactor_flying = 0;
        book->channels[index].reactor_call = 0;
    }
    for (uint32_t index = 0; index < CHAN_WATCH_CAP; index++) {
        chan_watch_item *item = &book->items[index];
        if (item->state == CHAN_WATCH_STATE_NONE || item->flying == 0) continue;
        item->flying = 0;
        item->call = 0;
        item->wait_s = 0;
        item->fresh = 0;
    }
}
