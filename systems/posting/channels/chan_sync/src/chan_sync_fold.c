#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/src/chan_sync_glue.h"

static bool valid_channel(uint8_t channel) {
    return channel >= 1 && channel <= CHANNELS_CHANNELS_MAX;
}

static void record_success(chan_sync_channel *chan, int64_t time_utc, const channels_ended *event, ev_bytes tail) {
    uint16_t bytes = event->remote_id_bytes;
    uint32_t narrowed;
    uint8_t count = 0;
    chan->last_ok_utc = time_utc;
    chan->last_ok_set = 1;
    chan->fail_streak = 0;
    if (bytes > CHANNELS_REMOTE_ID_MAX) bytes = CHANNELS_REMOTE_ID_MAX;
    if (tail.len < (uint32_t)bytes) { narrowed = tail.len; memcpy(&bytes, &narrowed, sizeof bytes); }
    narrowed = bytes;
    memcpy(&count, &narrowed, sizeof count);
    chan->last_ok_remote_bytes = count;
    memset(chan->last_ok_remote_id, 0, sizeof chan->last_ok_remote_id);
    if (bytes > 0 && tail.bytes != NULL) memcpy(chan->last_ok_remote_id, tail.bytes, bytes);
}

static void record_failure(chan_sync_channel *chan, int64_t time_utc, const channels_ended *event) {
    chan->last_fail_utc = time_utc;
    chan->last_fail_set = 1;
    chan->last_fail_status = event->http_status <= CHANNELS_HTTP_STATUS_MAX ? event->http_status : 0;
    chan->last_fail_result = event->result;
    chan->last_fail_outcome = event->outcall_outcome;
    if (chan->fail_streak < UINT32_MAX) chan->fail_streak++;
}

static void save_container(chan_sync_item *item, ev_bytes tail) {
    uint8_t count = 0;
    if (tail.len > CHANNELS_CALL_REF_MAX) count = CHANNELS_CALL_REF_MAX;
    else memcpy(&count, &tail.len, 1);
    memset(item->container_id, 0, sizeof item->container_id);
    if (count > 0 && tail.bytes != NULL) memcpy(item->container_id, tail.bytes, count);
    item->container_bytes = count;
}

static void free_item(chan_sync_item *item) {
    memset(item, 0, sizeof *item);
}

static bool ended_rearmed_token(const channels_ended *event) {
    if (event->operation == CHANNELS_OP_TOKEN_REFRESH) return false;
    if (event->result == CHANNELS_RESULT_LIVE || event->result == CHANNELS_RESULT_CONTAINER_READY) return true;
    if (event->result == CHANNELS_RESULT_RATE_LIMITED) return true;
    return event->result == CHANNELS_RESULT_CONTENT_REFUSED && event->http_status != 0;
}

void chan_sync_book_on_switch_set(chan_sync_book *book, const ev_head *head, const channels_switch_set *event) {
    (void)head;
    if (event->person == 0 || !valid_channel(event->channel) || event->enabled > 1) return;
    chan_sync_channel *chan = &book->channels[event->channel - 1];
    chan->channel = event->channel;
    chan->switch_on = event->enabled;
    chan->refresh_used = 0;
    chan->refresh_pending = 0;
    if (event->enabled != 0 && chan->halted != 0 && chan->halt_reason == CHANNELS_ALERT_AUTH_EXPIRED) {
        chan->halted = 0;
        chan->halt_reason = 0;
    }
}

static void init_started_slot(chan_sync_item *item, const channels_started *event) {
    free_item(item);
    memcpy(item->pub_id, event->pub_id, CHANNELS_ID_BYTES);
    item->channel = event->channel;
}

static bool started_valid(const channels_started *event) {
    if (!valid_channel(event->channel) || event->service < 1 || event->service > CHANNELS_SERVICES_MAX) return false;
    return event->operation >= CHANNELS_OP_SEND && event->operation <= CHANNELS_OP_MAX;
}

static void assign_started(chan_sync_item *item, const channels_started *event) {
    item->call = event->call;
    item->operation = event->operation;
    item->attempt = event->attempt;
    item->step = event->step <= CHANNELS_STEP_MAX ? event->step : CHANNELS_STEP_SINGLE;
    item->phase = event->operation == CHANNELS_OP_CHECK ? CHAN_PHASE_CHECK_IN_FLIGHT : CHAN_PHASE_IN_FLIGHT;
    item->wait_s = 0;
    item->fresh = 0;
}

void chan_sync_book_on_started(chan_sync_book *book, const ev_head *head, const channels_started *event) {
    uint32_t index;
    chan_sync_channel *chan;
    if (!started_valid(event)) return;
    index = chan_sync_find_by_pub(book, event->pub_id);
    if (index == CHAN_SYNC_QUEUE_CAP) {
        index = chan_sync_find_free(book);
        if (index == CHAN_SYNC_QUEUE_CAP) return;
        init_started_slot(&book->items[index], event);
    }
    assign_started(&book->items[index], event);
    if (event->operation == CHANNELS_OP_TOKEN_REFRESH) {
        chan = &book->channels[event->channel - 1];
        chan->refresh_used = 1;
        chan->refresh_pending = 0;
        chan->last_refresh_utc = chan_sync_time_utc(head);
        chan->refresh_time_set = 1;
    }
    if (event->call >= book->next_call) book->next_call = event->call;
}

static void fold_ended_live_or_step(chan_sync_channel *chan, chan_sync_item *item,
                                    const channels_ended *event, ev_bytes tail) {
    if (event->result == CHANNELS_RESULT_CONTAINER_READY) {
        save_container(item, tail);
        item->phase = CHAN_PHASE_DUE;
        item->step = CHANNELS_STEP_PUBLISH;
        item->operation = CHANNELS_OP_PUBLISH_STEP;
        item->call = 0;
        item->wait_s = 0;
        item->fresh = 0;
        item->checks_done = 0;
        item->retry_count = 0;
        return;
    }
    if (event->result == CHANNELS_RESULT_REFRESHED) {
        chan->halted = 0;
        chan->halt_reason = 0;
        chan->refresh_pending = 0;
    }
    free_item(item);
}

static void fold_ended_wait(chan_sync_channel *chan, chan_sync_item *item, const channels_ended *event) {
    uint32_t wait_s = chan_sync_clamp_wait(event->wait_s);
    item->call = 0;
    item->phase = event->operation == CHANNELS_OP_CHECK ? CHAN_PHASE_UNKNOWN_WAIT : CHAN_PHASE_DUE;
    if (event->result == CHANNELS_RESULT_QUEUE_BUSY) {
        item->wait_s = wait_s > 0 ? wait_s : CHAN_SYNC_BUSY_WAIT_S;
        item->fresh = 1;
        return;
    }
    if (event->result == CHANNELS_RESULT_RATE_LIMITED) {
        if (wait_s > chan->wait_s) { chan->wait_s = wait_s; chan->fresh = 1; }
        return;
    }
    item->phase = CHAN_PHASE_DUE;
    item->wait_s = wait_s;
    item->fresh = wait_s > 0 ? 1 : 0;
    if (event->operation != CHANNELS_OP_CHECK && item->retry_count < UINT8_MAX) item->retry_count++;
}

static void fold_ended_unknown(chan_sync_channel *chan, chan_sync_item *item, const channels_ended *event) {
    item->call = 0;
    item->unknown_reason = event->reason <= CHANNELS_UNKNOWN_MAX ? event->reason : CHANNELS_UNKNOWN_RESTART;
    if (event->outcall_outcome == OUTCALL_OUTCOME_UNAUTHORIZED) {
        chan->halted = 1;
        chan->halt_reason = CHANNELS_ALERT_AUTH_EXPIRED;
        chan->refresh_pending = 1;
    }
    if (chan->outcome_class == EDITORIAL_CLASS_LISTING && item->checks_done < CHAN_SYNC_CHECKS_MAX) {
        item->phase = CHAN_PHASE_UNKNOWN_WAIT;
        return;
    }
    free_item(item);
}

static void fold_ended_terminal(chan_sync_channel *chan, chan_sync_item *item, const channels_ended *event) {
    if (event->result == CHANNELS_RESULT_AUTH_REFUSED) {
        chan->halted = 1;
        chan->halt_reason = event->outcall_outcome == OUTCALL_OUTCOME_NOT_CONFIGURED
                                ? CHANNELS_ALERT_NOT_CONFIGURED
                                : CHANNELS_ALERT_AUTH_EXPIRED;
        if (event->outcall_outcome == OUTCALL_OUTCOME_NOT_CONFIGURED) {
            item->call = 0;
            item->phase = event->operation == CHANNELS_OP_CHECK ? CHAN_PHASE_UNKNOWN_WAIT : CHAN_PHASE_DUE;
            return;
        }
        if (event->operation == CHANNELS_OP_CHECK) {
            item->call = 0;
            item->phase = CHAN_PHASE_UNKNOWN_WAIT;
            return;
        }
    }
    free_item(item);
}

static bool ended_is_ok(uint8_t result) {
    return result == CHANNELS_RESULT_LIVE || result == CHANNELS_RESULT_CONTAINER_READY ||
           result == CHANNELS_RESULT_REFRESHED;
}

static bool ended_is_wait(uint8_t result) {
    return result == CHANNELS_RESULT_RETRY || result == CHANNELS_RESULT_RATE_LIMITED ||
           result == CHANNELS_RESULT_QUEUE_BUSY;
}

static void apply_ended_item(chan_sync_channel *chan, chan_sync_item *item,
                             const channels_ended *event, ev_bytes tail) {
    if (ended_is_ok(event->result)) fold_ended_live_or_step(chan, item, event, tail);
    else if (ended_is_wait(event->result)) fold_ended_wait(chan, item, event);
    else if (event->result == CHANNELS_RESULT_UNKNOWN) fold_ended_unknown(chan, item, event);
    else fold_ended_terminal(chan, item, event);
}

void chan_sync_book_on_ended(chan_sync_book *book, const ev_head *head, const channels_ended *event, ev_bytes tail) {
    uint32_t index;
    chan_sync_channel *chan;
    if (!valid_channel(event->channel)) return;
    chan = &book->channels[event->channel - 1];
    if (ended_is_ok(event->result)) record_success(chan, chan_sync_time_utc(head), event, tail);
    else if (event->result != CHANNELS_RESULT_QUEUE_BUSY) record_failure(chan, chan_sync_time_utc(head), event);
    if (ended_rearmed_token(event) && chan->refresh_used != 0 && chan->halted == 0) chan->refresh_used = 0;
    index = chan_sync_find_by_pub(book, event->pub_id);
    if (index == CHAN_SYNC_QUEUE_CAP) return;
    apply_ended_item(chan, &book->items[index], event, tail);
}
