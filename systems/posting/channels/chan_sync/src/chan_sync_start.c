#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/src/chan_sync_glue.h"

static bool emit_restart_ended(const chan_sync_item *item, ev_out *out) {
    channels_ended ended;
    memset(&ended, 0, sizeof ended);
    memcpy(ended.pub_id, item->pub_id, CHANNELS_ID_BYTES);
    ended.call = item->call;
    ended.operation = item->operation;
    ended.attempt = item->attempt <= CHANNELS_ATTEMPTS_MAX ? item->attempt : CHANNELS_ATTEMPTS_MAX;
    ended.channel = item->channel;
    ended.result = CHANNELS_RESULT_UNKNOWN;
    ended.outcall_outcome = OUTCALL_OUTCOME_UNKNOWN;
    ended.reason = CHANNELS_UNKNOWN_RESTART;
    ended.step = item->step;
    if (chan_sync_emit_ended(out, &ended, 0) == NULL) return false;
    ev_commit(out);
    return true;
}

static bool emit_restart_check(const chan_sync_item *item, ev_out *out) {
    channels_check_wanted wanted;
    uint8_t next_check = item->checks_done;
    next_check += 1;
    memset(&wanted, 0, sizeof wanted);
    memcpy(wanted.pub_id, item->pub_id, CHANNELS_ID_BYTES);
    wanted.channel = item->channel;
    wanted.step = item->step;
    wanted.check_number = next_check;
    wanted.reason = CHANNELS_UNKNOWN_RESTART;
    wanted.wait_s = chan_sync_backoff_s(CHAN_SYNC_CHECK_BASE_S, CHAN_SYNC_CHECK_CAP_S, item->checks_done);
    return chan_sync_emit_check_wanted(out, &wanted);
}

static bool emit_restart_follow(const chan_sync_channel *chan, const chan_sync_item *item, ev_out *out) {
    channels_alert alert;
    bool repeatable = item->operation != CHANNELS_OP_EDIT && item->operation != CHANNELS_OP_DELETE;
    bool checkable = repeatable && chan->outcome_class == EDITORIAL_CLASS_LISTING &&
                     item->checks_done < CHAN_SYNC_CHECKS_MAX;
    if ((chan->flags & EDITORIAL_CHAN_TWO_STEP) != 0 && item->step != CHANNELS_STEP_PUBLISH) {
        checkable = checkable && item->container_bytes > 0;
    }
    if (checkable) return emit_restart_check(item, out);
    memset(&alert, 0, sizeof alert);
    memcpy(alert.pub_id, item->pub_id, CHANNELS_ID_BYTES);
    alert.channel = item->channel;
    alert.reason = CHANNELS_ALERT_UNKNOWN_GAVE_UP;
    return chan_sync_emit_alert(out, &alert);
}

static bool emit_restart_refresh_alert(const chan_sync_item *item, ev_out *out) {
    channels_alert alert;
    memset(&alert, 0, sizeof alert);
    memcpy(alert.pub_id, item->pub_id, CHANNELS_ID_BYTES);
    alert.channel = item->channel;
    alert.reason = CHANNELS_ALERT_AUTH_EXPIRED;
    alert.stopped = 1;
    return chan_sync_emit_alert(out, &alert);
}

static bool end_at_start(const chan_sync_after *after, const chan_sync_item *item, ev_out *out) {
    const chan_sync_channel *chan = &after->book.channels[item->channel - 1];
    if (item->operation == CHANNELS_OP_TOKEN_REFRESH) {
        return chan_sync_takes_token(chan->service) || emit_restart_refresh_alert(item, out);
    }
    return emit_restart_ended(item, out) && emit_restart_follow(chan, item, out);
}

void chan_sync_on_rt_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    chan_sync_after *after = chan_sync_begin(view, head, out);
    if (after == NULL) return;
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *item = &after->book.items[index];
        if (chan_sync_ends_at_start(item) && !end_at_start(after, item, out)) return;
    }
    chan_sync_book_on_rt_started(&after->book, head, event);
    chan_sync_wake_after_start(out);
}

void chan_sync_on_switch_set(const ev_view *view, const ev_head *head, const channels_switch_set *event, ev_out *out) {
    chan_sync_after *after = chan_sync_begin(view, head, out);
    if (after == NULL) return;
    chan_sync_book_on_switch_set(&after->book, head, event);
    chan_sync_wake_after_step(out);
}

void chan_sync_on_picture_said(const ev_view *view, const ev_head *head, const channels_picture_said *event, ev_out *out) {
    chan_sync_after *after = chan_sync_begin(view, head, out);
    if (after == NULL) return;
    chan_sync_book_on_picture_said(&after->book, head, event);
    chan_sync_wake_after_step(out);
}

void chan_sync_on_store_seen(const ev_view *view, const ev_head *head, const channels_store_seen *event, ev_out *out) {
    chan_sync_after *after = chan_sync_begin(view, head, out);
    if (after == NULL) return;
    chan_sync_book_on_store_seen(&after->book, head, event);
    chan_sync_wake_after_step(out);
}

void chan_sync_on_pub_due(const ev_view *view, const ev_head *head, const editorial_pub_due *event, ev_out *out) {
    chan_sync_after *after = chan_sync_begin(view, head, out);
    if (after == NULL) return;
    chan_sync_book_on_pub_due(&after->book, head, event);
    chan_sync_wake_after_step(out);
}

void chan_sync_on_channel_desc(const ev_view *view, const ev_head *head, const editorial_channel_desc *event,
                               ev_out *out) {
    chan_sync_after *after = chan_sync_begin(view, head, out);
    if (after == NULL) return;
    chan_sync_book_on_channel_desc(&after->book, head, event);
    chan_sync_wake_after_step(out);
}

void chan_sync_on_channel_set(const ev_view *view, const ev_head *head, const editorial_channel_set *event,
                              ev_out *out) {
    chan_sync_after *after = chan_sync_begin(view, head, out);
    if (after == NULL) return;
    chan_sync_book_on_channel_set(&after->book, head, event);
    chan_sync_wake_after_step(out);
}
