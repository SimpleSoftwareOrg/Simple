#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_watch/src/chan_watch_glue.h"

static void fill_call_arg(const chan_watch_item *item, outcall_want *want) {
    channels_call_arg arg;
    uint16_t ref_len = item->remote_id_bytes;
    memset(&arg, 0, sizeof arg);
    memcpy(arg.pub_id, item->pub_id, CHANNELS_ID_BYTES);
    arg.revision = item->revision;
    arg.attempt = 1;
    arg.channel = item->channel;
    arg.step = item->step;
    if (ref_len > CHANNELS_CALL_REF_MAX) ref_len = CHANNELS_CALL_REF_MAX;
    if (ref_len > 0 && item->owes_list == 0) {
        memcpy(&arg.ref_bytes, &ref_len, 1);
        memcpy(arg.ref, item->remote_id, ref_len);
    }
    memcpy(want->arg, &arg, sizeof arg);
}

static void fill_started_event(const chan_watch_channel *chan, const chan_watch_item *item, uint32_t call,
                               channels_watch_started *started) {
    memset(started, 0, sizeof *started);
    memcpy(started->pub_id, item->pub_id, CHANNELS_ID_BYTES);
    started->call = call;
    started->operation = CHANNELS_OP_CHECK;
    started->channel = chan->channel;
    started->service = chan->service;
    started->step = item->step;
}

static bool start_check(chan_watch_after *after, const chan_watch_item *item, ev_out *out) {
    const chan_watch_channel *chan = &after->book.channels[item->channel - 1];
    channels_watch_started started;
    outcall_want want;
    uint32_t call = chan_watch_next_call_of(&after->book);
    fill_started_event(chan, item, call, &started);
    memset(&want, 0, sizeof want);
    want.call = call;
    want.service = chan->service;
    want.operation = CHANNELS_OP_CHECK;
    want.budget_ms = CHAN_WATCH_BUDGET_MS;
    want.attempts_max = CHAN_WATCH_ATTEMPTS;
    fill_call_arg(item, &want);
    if (!chan_watch_emit_started(out, &started) || !chan_watch_emit_want(out, &want)) return false;
    chan_watch_book_on_watch_started(&after->book, &after->head, &started);
    return true;
}

static bool may_ask_list(const ev_view *view, uint8_t channel) {
    const chan_sync_book *sync = chan_watch_read_sync(view);
    const chan_sync_channel *chan = chan_sync_channel_of(sync, channel);
    return chan_sync_switch_is_on(sync, channel) && chan != NULL && chan->halted == 0;
}

static bool pick_for_channel(const ev_view *view, chan_watch_after *after, uint8_t channel, ev_out *out) {
    const chan_watch_channel *chan = &after->book.channels[channel - 1];
    uint32_t index;
    if (!chan_watch_chan_watchable(chan) || chan->reactor_flying != 0) return false;
    if (chan_watch_chan_flying(&after->book, channel) || chan->wait_s > 0) return false;
    index = chan_watch_pick_ready(&after->book, channel);
    if (index == CHAN_WATCH_CAP) return false;
    if (after->book.items[index].owes_list == 0 || may_ask_list(view, channel)) {
        return start_check(after, &after->book.items[index], out);
    }
    chan_watch_tell_gone_unread(after, index, out);
    return true;
}

void chan_watch_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    chan_watch_after *after = chan_watch_begin(view, head, out);
    uint32_t started = 0;
    if (after == NULL) return;
    chan_watch_book_on_clock_tick(&after->book, head, event);
    if (head->time_us != INT64_MIN) {
        for (uint8_t channel = 1; channel <= CHANNELS_CHANNELS_MAX && started < CHAN_WATCH_MAX_PER_TICK; channel++) {
            if (pick_for_channel(view, after, channel, out)) started += 1;
        }
    }
    chan_watch_wake_after_tick(out, event);
}

void chan_watch_on_rt_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    chan_watch_after *after = chan_watch_begin(view, head, out);
    if (after == NULL) return;
    chan_watch_book_on_rt_started(&after->book, head, event);
    chan_watch_wake_after_start(out);
}

void chan_watch_on_watch_config(const ev_view *view, const ev_head *head, const channels_watch_config *event, ev_out *out) {
    chan_watch_after *after = chan_watch_begin(view, head, out);
    if (after == NULL) return;
    chan_watch_book_on_watch_config(&after->book, head, event);
    chan_watch_wake_after_step(out);
}

void chan_watch_on_watch_until_set(const ev_view *view, const ev_head *head, const channels_watch_until_set *event,
                              ev_out *out) {
    chan_watch_after *after = chan_watch_begin(view, head, out);
    if (after == NULL) return;
    chan_watch_book_on_watch_until_set(&after->book, head, event);
    chan_watch_wake_after_step(out);
}

void chan_watch_on_channels_started(const ev_view *view, const ev_head *head, const channels_started *event, ev_out *out) {
    chan_watch_after *after = chan_watch_begin(view, head, out);
    if (after == NULL) return;
    chan_watch_book_on_channels_started(&after->book, head, event);
    chan_watch_wake_after_step(out);
}

void chan_watch_on_channels_ended(const ev_view *view, const ev_head *head, const channels_ended *event, ev_out *out) {
    chan_watch_after *after = chan_watch_begin(view, head, out);
    if (after == NULL) return;
    chan_watch_book_on_channels_ended(&after->book, head, event);
    chan_watch_wake_after_step(out);
}

void chan_watch_on_pub_live(const ev_view *view, const ev_head *head, const editorial_pub_live *event, ev_out *out) {
    chan_watch_after *after = chan_watch_begin(view, head, out);
    ev_bytes empty = {.bytes = NULL, .len = 0};
    if (after == NULL) return;
    chan_watch_book_on_pub_live(&after->book, head, event, empty);
    chan_watch_wake_after_step(out);
}

void chan_watch_on_pub_failed(const ev_view *view, const ev_head *head, const editorial_pub_failed *event, ev_out *out) {
    chan_watch_after *after = chan_watch_begin(view, head, out);
    if (after == NULL) return;
    chan_watch_book_on_pub_failed(&after->book, head, event);
    chan_watch_wake_after_step(out);
}

void chan_watch_on_post_withdrawn(const ev_view *view, const ev_head *head, const editorial_post_withdrawn *event,
                             ev_out *out) {
    chan_watch_after *after = chan_watch_begin(view, head, out);
    if (after == NULL) return;
    chan_watch_book_on_post_withdrawn(&after->book, head, event);
    chan_watch_wake_after_step(out);
}

void chan_watch_on_pub_due(const ev_view *view, const ev_head *head, const editorial_pub_due *event, ev_out *out) {
    chan_watch_after *after = chan_watch_begin(view, head, out);
    if (after == NULL) return;
    chan_watch_book_on_pub_due(&after->book, head, event);
    chan_watch_wake_after_step(out);
}

void chan_watch_on_channel_desc(const ev_view *view, const ev_head *head, const editorial_channel_desc *event, ev_out *out) {
    chan_watch_after *after = chan_watch_begin(view, head, out);
    if (after == NULL) return;
    chan_watch_book_on_channel_desc(&after->book, head, event);
    chan_watch_wake_after_step(out);
}

void chan_watch_on_channel_set(const ev_view *view, const ev_head *head, const editorial_channel_set *event, ev_out *out) {
    chan_watch_after *after = chan_watch_begin(view, head, out);
    if (after == NULL) return;
    chan_watch_book_on_channel_set(&after->book, head, event);
    chan_watch_wake_after_step(out);
}
