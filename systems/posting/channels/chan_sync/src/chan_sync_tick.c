#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/src/chan_sync_glue.h"

static const char item_refs[] = "0123";
static const char carousel_ref[] = "carousel";

static void fill_call_arg(const chan_sync_item *item, uint16_t operation, uint16_t attempt, outcall_want *want) {
    channels_call_arg arg;
    memset(&arg, 0, sizeof arg);
    memcpy(arg.pub_id, item->pub_id, CHANNELS_ID_BYTES);
    arg.revision = item->revision;
    arg.attempt = attempt;
    arg.channel = item->channel;
    arg.step = item->step;
    if (operation == CHANNELS_OP_SEND && item->stage == CHAN_STAGE_CAROUSEL_ITEM) {
        arg.ref_bytes = 1;
        arg.ref[0] = item_refs[item->carousel.done];
    } else if (operation == CHANNELS_OP_SEND && item->stage == CHAN_STAGE_CAROUSEL) {
        memcpy(arg.ref, carousel_ref, sizeof carousel_ref - 1);
        arg.ref_bytes = sizeof carousel_ref - 1;
    } else if (item->container_bytes > 0 && item->container_bytes <= CHANNELS_CALL_REF_MAX) {
        arg.ref_bytes = item->container_bytes;
        memcpy(arg.ref, item->container_id, item->container_bytes);
    }
    memcpy(want->arg, &arg, sizeof arg);
}

static void fill_started(const chan_sync_channel *chan, const chan_sync_item *item,
                         uint32_t call, channels_started *started) {
    uint16_t attempt = item->attempt;
    if (started->operation != CHANNELS_OP_CHECK) {
        if (attempt < CHANNELS_ATTEMPTS_MAX) attempt += 1;
        else attempt = CHANNELS_ATTEMPTS_MAX;
    } else if (attempt == 0) {
        attempt = 1;
    }
    memcpy(started->pub_id, item->pub_id, CHANNELS_ID_BYTES);
    started->call = call;
    started->attempt = attempt;
    started->channel = chan->channel;
    started->service = chan->service;
    started->step = item->step;
}

static chan_sync_item as_it_leaves(const chan_sync_channel *chan, const chan_sync_item *item, uint16_t operation) {
    chan_sync_item leaves = *item;
    if (operation == CHANNELS_OP_SEND) chan_sync_item_leaves_as(&leaves, chan_sync_send_step(chan->service));
    return leaves;
}

static bool start_item(chan_sync_after *after, const chan_sync_item *waiting, uint16_t operation, ev_out *out) {
    const chan_sync_channel *chan = &after->book.channels[waiting->channel - 1];
    const chan_sync_item item = as_it_leaves(chan, waiting, operation);
    channels_started started;
    outcall_want want;
    uint32_t call = chan_sync_next_call_of(&after->book);
    memset(&started, 0, sizeof started);
    started.operation = operation;
    fill_started(chan, &item, call, &started);
    memset(&want, 0, sizeof want);
    want.call = call;
    want.service = chan->service;
    want.operation = operation;
    want.budget_ms = CHAN_SYNC_BUDGET_MS;
    want.attempts_max = CHAN_SYNC_ATTEMPTS;
    fill_call_arg(&item, operation, started.attempt, &want);
    if (!chan_sync_emit_started(out, &started) || !chan_sync_emit_want(out, &want)) return false;
    chan_sync_book_on_started(&after->book, &after->head, &started);
    return true;
}

static void start_refresh_item(chan_sync_after *after, uint8_t channel, ev_out *out) {
    chan_sync_item item;
    if (chan_sync_refresh_flying(&after->book)) return;
    memset(&item, 0, sizeof item);
    item.channel = channel;
    item.operation = CHANNELS_OP_TOKEN_REFRESH;
    (void)start_item(after, &item, CHANNELS_OP_TOKEN_REFRESH, out);
}

static void start_with_token(chan_sync_after *after, uint32_t index, uint16_t operation, ev_out *out) {
    const chan_sync_item *item = &after->book.items[index];
    const chan_sync_channel *chan = &after->book.channels[item->channel - 1];
    int64_t now_utc = posting_media_time_utc(after->head.time_us);
    if (chan_sync_token_held(chan, now_utc)) {
        (void)start_item(after, item, operation, out);
        return;
    }
    if (chan_sync_token_wait(chan, now_utc) == 0) start_refresh_item(after, item->channel, out);
}

static bool quota_gate(chan_sync_after *after, const chan_sync_channel *chan, uint8_t channel, ev_out *out) {
    int64_t now_utc = posting_media_time_utc(after->head.time_us);
    uint32_t index = chan_sync_pick_due(&after->book, channel, now_utc);
    chan_sync_item *item;
    if (index == CHAN_SYNC_QUEUE_CAP) return false;
    if (chan_sync_refuse_unsent(after, index, out)) return false;
    item = &after->book.items[index];
    if (item->operation == CHANNELS_OP_EDIT || item->operation == CHANNELS_OP_DELETE) return true;
    if ((chan->flags & EDITORIAL_CHAN_TWO_STEP) == 0 || item->stage != CHAN_STAGE_FIRST) return true;
    if (!posting_media_quota_needs_read(&chan->quota, now_utc)) return true;
    (void)chan_sync_start_quota(after, channel, item, out);
    return false;
}

static void ask_picture(chan_sync_after *after, const chan_sync_item *item, ev_out *out) {
    channels_picture_wanted wanted = {.since_utc = posting_content_since(after->content, item->post_id), .channel = item->channel};
    memcpy(wanted.pub_id, item->pub_id, CHANNELS_ID_BYTES);
    if (!chan_sync_emit_picture_wanted(out, &wanted)) return;
    chan_sync_book_on_picture_wanted(&after->book, &after->head, &wanted);
}

static uint32_t pick_past_picture(chan_sync_after *after, uint8_t channel, uint32_t index, ev_out *out) {
    const chan_sync_item *item = &after->book.items[index];
    const chan_sync_picture_step step = chan_sync_picture_of(after, item);
    if (step == CHAN_PICTURE_GO) return index;
    if (step == CHAN_PICTURE_ASK) ask_picture(after, item, out);
    return chan_sync_pick_follow(&after->book, channel);
}

static uint16_t leaves_by(const chan_sync_channel *chan, const chan_sync_item *item) {
    const bool is_whole = item->operation == CHANNELS_OP_PUBLISH_STEP && chan_sync_send_step(chan->service) == CHANNELS_STEP_SINGLE;
    return is_whole ? CHANNELS_OP_SEND : item->operation;
}

static void pick_ready_call(chan_sync_after *after, const chan_sync_channel *chan, uint8_t channel, ev_out *out) {
    uint32_t index = chan_sync_pick_check(&after->book, channel);
    if (index < CHAN_SYNC_QUEUE_CAP) {
        start_with_token(after, index, CHANNELS_OP_CHECK, out);
        return;
    }
    if (chan->switch_on == 0) return;
    if (!quota_gate(after, chan, channel, out)) return;
    index = chan_sync_pick_due(&after->book, channel, posting_media_time_utc(after->head.time_us));
    if (index == CHAN_SYNC_QUEUE_CAP) return;
    index = pick_past_picture(after, channel, index, out);
    if (index == CHAN_SYNC_QUEUE_CAP) return;
    start_with_token(after, index, leaves_by(chan, &after->book.items[index]), out);
}

static void tell_late_behind_key(chan_sync_after *after, const chan_sync_channel *chan, uint8_t channel, ev_out *out) {
    uint32_t index;
    if (!chan_sync_chan_usable(chan) || chan->switch_on == 0) return;
    index = chan_sync_pick_late(&after->book, channel, posting_media_time_utc(after->head.time_us));
    if (index < CHAN_SYNC_QUEUE_CAP) (void)chan_sync_refuse_unsent(after, index, out);
}

static void pick_for_channel(chan_sync_after *after, uint8_t channel, ev_out *out) {
    const chan_sync_channel *chan = &after->book.channels[channel - 1];
    if (chan_sync_chan_flying(&after->book, channel)) return;
    if (chan_sync_hand_over(after, channel, out) || chan_sync_is_by_hand(chan)) return;
    if (chan_sync_key_holds(chan)) {
        tell_late_behind_key(after, chan, channel, out);
        return;
    }
    if (chan_sync_refresh_due(chan)) {
        start_refresh_item(after, channel, out);
        return;
    }
    if (!chan_sync_chan_usable(chan) || chan->wait_s > 0) return;
    if (chan_sync_look_asks(chan) && chan_sync_token_wait(chan, posting_media_time_utc(after->head.time_us)) == 0) {
        start_refresh_item(after, channel, out);
        return;
    }
    pick_ready_call(after, chan, channel, out);
}

void chan_sync_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    chan_sync_after *after = chan_sync_begin(view, head, out);
    if (after == NULL) return;
    chan_sync_book_on_clock_tick(&after->book, head, event);
    if (head->time_us != INT64_MIN) {
        for (uint8_t channel = 1; channel <= CHANNELS_CHANNELS_MAX; channel++) {
            pick_for_channel(after, channel, out);
        }
    }
    chan_sync_tell_room(after, out);
    chan_sync_wake_after_tick(out, event);
}
