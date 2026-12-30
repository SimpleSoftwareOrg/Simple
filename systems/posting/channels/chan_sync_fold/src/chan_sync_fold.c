#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync_fold/chan_sync_fold.h"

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

static bool ended_proves_nothing(const channels_ended *event) {
    if (event->http_status != 0) return false;
    return event->result == CHANNELS_RESULT_CONTENT_REFUSED || event->outcall_outcome == OUTCALL_OUTCOME_NOT_CONFIGURED;
}

static bool ended_concerns_one_post(const channels_ended *event) {
    return event->result == CHANNELS_RESULT_CONTENT_REFUSED &&
           (event->operation == CHANNELS_OP_EDIT || event->operation == CHANNELS_OP_DELETE);
}

static void record_failure(chan_sync_channel *chan, int64_t time_utc, const channels_ended *event) {
    chan->last_fail_utc = time_utc;
    chan->last_fail_set = 1;
    chan->last_fail_status = event->http_status <= CHANNELS_HTTP_STATUS_MAX ? event->http_status : 0;
    chan->last_fail_result = event->result;
    chan->last_fail_outcome = event->outcall_outcome;
    if (ended_proves_nothing(event) || ended_concerns_one_post(event)) return;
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

void chan_sync_item_set_stage(chan_sync_item *item, uint8_t stage) {
    item->stage = stage;
    item->step = stage == CHAN_STAGE_PUBLISH ? CHANNELS_STEP_PUBLISH : CHANNELS_STEP_CONTAINER;
    item->operation = stage == CHAN_STAGE_PUBLISH ? CHANNELS_OP_PUBLISH_STEP : CHANNELS_OP_SEND;
    item->phase = CHAN_PHASE_DUE;
    item->call = 0;
    item->wait_s = 0;
    item->fresh = 0;
    item->checks_done = 0;
    item->retry_count = 0;
}

void chan_sync_item_leaves_as(chan_sync_item *item, uint8_t step) {
    item->step = step;
    if (step != CHANNELS_STEP_SINGLE) return;
    item->stage = CHAN_STAGE_FIRST;
    memset(&item->carousel, 0, sizeof item->carousel);
    save_container(item, (ev_bytes){.bytes = NULL, .len = 0});
}

static posting_media_carousel_ready carousel_ready_of(const channels_carousel_item_ready *event, ev_bytes tail) {
    posting_media_carousel_ready ready = {.tail = tail.bytes, .tail_len = tail.len,
                                          .container_id_bytes = event->container_id_bytes,
                                          .channel = event->channel, .slot = event->slot, .total = event->total};
    return ready;
}

void chan_sync_book_on_carousel_item_ready(chan_sync_book *book, const ev_head *head,
                                           const channels_carousel_item_ready *event, ev_bytes tail) {
    posting_media_carousel_ready ready;
    uint32_t index;
    chan_sync_item *item;
    (void)head;
    if (book == NULL || event == NULL || !valid_channel(event->channel)) return;
    index = chan_sync_find_by_pub(book, event->pub_id);
    if (index == CHAN_SYNC_QUEUE_CAP) return;
    item = &book->items[index];
    if (item->channel != event->channel) return;
    ready = carousel_ready_of(event, tail);
    if (!posting_media_carousel_ready_add(&item->carousel, &ready)) return;
    if (item->carousel.done < item->carousel.total) chan_sync_item_set_stage(item, CHAN_STAGE_CAROUSEL_ITEM);
    else chan_sync_item_set_stage(item, CHAN_STAGE_CAROUSEL);
}

void chan_sync_book_on_switch_set(chan_sync_book *book, const ev_head *head, const channels_switch_set *event) {
    (void)head;
    if (event->person == 0 || !valid_channel(event->channel) || event->enabled > 1) return;
    chan_sync_channel *chan = &book->channels[event->channel - 1];
    chan->channel = event->channel;
    chan->switch_on = event->enabled;
    chan->refresh_used = 0;
    chan->refresh_pending = 0;
    if (event->enabled == 0) return;
    chan->halted = 0;
    chan->halt_reason = 0;
    chan->fail_streak = 0;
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

static bool call_is_own(const chan_sync_book *book, const outcall_done *event) {
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *item = &book->items[index];
        bool flying = item->phase == CHAN_PHASE_IN_FLIGHT || item->phase == CHAN_PHASE_CHECK_IN_FLIGHT;
        if (flying && item->call == event->call) return true;
    }
    return false;
}

void chan_sync_book_on_outcall_done(chan_sync_book *book, const ev_head *head, const outcall_done *event) {
    bool no_token = event->outcome == OUTCALL_OUTCOME_UNAUTHORIZED || event->outcome == OUTCALL_OUTCOME_NOT_CONFIGURED;
    (void)head;
    if (!no_token || event->operation != CHANNELS_OP_CHECK || call_is_own(book, event)) return;
    for (uint32_t index = 0; index < CHANNELS_CHANNELS_MAX; index++) {
        chan_sync_channel *chan = &book->channels[index];
        if (chan->service != event->service || chan->halted != 0 || !chan_sync_takes_token(chan->service)) continue;
        chan->token_use_s = 0;
        chan->refresh_pending = CHAN_SYNC_REFRESH_FOR_LOOK;
    }
}

static void init_started_slot(chan_sync_item *item, const channels_started *event) {
    free_item(item);
    memcpy(item->pub_id, event->pub_id, CHANNELS_ID_BYTES);
    item->channel = event->channel;
    item->step = event->step <= CHANNELS_STEP_MAX ? event->step : CHANNELS_STEP_SINGLE;
}

static bool started_valid(const channels_started *event) {
    if (!valid_channel(event->channel) || event->service < 1 || event->service > CHANNELS_SERVICES_MAX) return false;
    return event->operation >= CHANNELS_OP_SEND && event->operation <= CHANNELS_OP_MAX;
}

static void assign_started(chan_sync_item *item, const channels_started *event) {
    item->call = event->call;
    item->operation = event->operation;
    item->attempt = event->attempt;
    if (event->operation == CHANNELS_OP_SEND) chan_sync_item_leaves_as(item, chan_sync_send_step(event->service));
    item->phase = event->operation == CHANNELS_OP_CHECK ? CHAN_PHASE_CHECK_IN_FLIGHT : CHAN_PHASE_IN_FLIGHT;
    item->has_left = 0;
    item->wait_s = 0;
    item->fresh = 0;
}

static bool quota_started(const channels_started *event) {
    return event->operation == CHANNELS_OP_CHECK && posting_media_id_zero(event->pub_id, CHANNELS_ID_BYTES);
}

static void token_refresh_started(chan_sync_channel *chan, const ev_head *head) {
    chan->refresh_used = 1;
    chan->refresh_pending = 0;
    chan->last_refresh_utc = (head == NULL ? 0 : posting_media_time_utc(head->time_us));
    chan->refresh_time_set = 1;
}

static void advance_next_call(chan_sync_book *book, uint32_t call) {
    if (call >= book->next_call) book->next_call = call;
}

void chan_sync_book_on_started(chan_sync_book *book, const ev_head *head, const channels_started *event) {
    uint32_t index;
    if (!started_valid(event)) return;
    if (quota_started(event)) {
        book->channels[event->channel - 1].quota.call = event->call;
        advance_next_call(book, event->call);
        return;
    }
    index = chan_sync_find_by_pub(book, event->pub_id);
    if (index == CHAN_SYNC_QUEUE_CAP) {
        index = chan_sync_find_place(book, 0, CHAN_NO_ROOM_FOLLOW);
        if (index == CHAN_SYNC_QUEUE_CAP) return;
        init_started_slot(&book->items[index], event);
    }
    assign_started(&book->items[index], event);
    if (event->operation == CHANNELS_OP_TOKEN_REFRESH) {
        token_refresh_started(&book->channels[event->channel - 1], head);
    }
    advance_next_call(book, event->call);
}

static void fold_ended_live_or_step(chan_sync_channel *chan, chan_sync_item *item,
                                    const channels_ended *event, ev_bytes tail) {
    if (event->result == CHANNELS_RESULT_CONTAINER_READY) {
        save_container(item, tail);
        chan_sync_item_set_stage(item, CHAN_STAGE_PUBLISH);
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
    uint32_t wait_s = posting_media_clamp_wait(event->wait_s);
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

static void fold_refresh_wait(chan_sync_channel *chan, chan_sync_item *item, const channels_ended *event) {
    uint32_t wait_s = posting_media_clamp_wait(event->wait_s);
    if (wait_s == 0) wait_s = CHAN_SYNC_BUSY_WAIT_S;
    if (wait_s > chan->wait_s) {
        chan->wait_s = wait_s;
        chan->fresh = 1;
    }
    chan->halted = 0;
    chan->halt_reason = 0;
    chan->refresh_pending = 0;
    free_item(item);
}

static void fold_token(chan_sync_channel *chan, const channels_ended *event) {
    if (!chan_sync_takes_token(chan->service)) return;
    if (event->operation == CHANNELS_OP_TOKEN_REFRESH) {
        chan->token_use_s = event->result == CHANNELS_RESULT_REFRESHED ? chan_sync_token_use(event->wait_s) : 0;
    } else if (event->outcall_outcome == OUTCALL_OUTCOME_UNAUTHORIZED ||
               event->outcall_outcome == OUTCALL_OUTCOME_NOT_CONFIGURED) {
        chan->token_use_s = 0;
    }
}

static void save_unknown_container(chan_sync_item *item, const channels_ended *event, ev_bytes tail) {
    if (event->operation != CHANNELS_OP_SEND || event->step != CHANNELS_STEP_CONTAINER) return;
    if (event->remote_id_bytes != tail.len || tail.len > CHANNELS_CALL_REF_MAX) return;
    if (tail.len > 0) {
        save_container(item, tail);
        return;
    }
    memset(item->container_id, 0, sizeof item->container_id);
    item->container_bytes = 0;
}

static void fold_ended_unknown(chan_sync_channel *chan, chan_sync_item *item, const channels_ended *event,
                               ev_bytes tail) {
    bool repeatable = item->operation != CHANNELS_OP_EDIT && item->operation != CHANNELS_OP_DELETE;
    item->call = 0;
    item->unknown_reason = event->reason <= CHANNELS_UNKNOWN_MAX ? event->reason : CHANNELS_UNKNOWN_RESTART;
    save_unknown_container(item, event, tail);
    if (event->outcall_outcome == OUTCALL_OUTCOME_UNAUTHORIZED) {
        chan->halted = 1;
        chan->halt_reason = CHANNELS_ALERT_AUTH_EXPIRED;
        chan->refresh_pending = CHAN_SYNC_REFRESH_AFTER_STOP;
    }
    if (repeatable && chan->outcome_class == CHAN_SYNC_FOLD_CLASS_LISTING && item->checks_done < CHAN_SYNC_CHECKS_MAX) {
        item->phase = CHAN_PHASE_UNKNOWN_WAIT;
        return;
    }
    free_item(item);
}

static void fold_ended_refused_key(chan_sync_channel *chan, chan_sync_item *item, const channels_ended *event) {
    chan->halted = 1;
    chan->halt_reason = event->outcall_outcome == OUTCALL_OUTCOME_NOT_CONFIGURED
                            ? CHANNELS_ALERT_NOT_CONFIGURED
                            : CHANNELS_ALERT_AUTH_EXPIRED;
    if (event->operation == CHANNELS_OP_TOKEN_REFRESH) {
        free_item(item);
        return;
    }
    item->call = 0;
    item->phase = event->operation == CHANNELS_OP_CHECK ? CHAN_PHASE_UNKNOWN_WAIT : CHAN_PHASE_DUE;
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
    bool waits = ended_is_wait(event->result);
    if (ended_is_ok(event->result)) fold_ended_live_or_step(chan, item, event, tail);
    else if (waits && event->operation == CHANNELS_OP_TOKEN_REFRESH) fold_refresh_wait(chan, item, event);
    else if (waits) fold_ended_wait(chan, item, event);
    else if (event->result == CHANNELS_RESULT_UNKNOWN) fold_ended_unknown(chan, item, event, tail);
    else if (event->result == CHANNELS_RESULT_AUTH_REFUSED) fold_ended_refused_key(chan, item, event);
    else free_item(item);
}

static bool ended_may_be_public(const channels_ended *event) {
    if (event->operation != CHANNELS_OP_SEND && event->operation != CHANNELS_OP_PUBLISH_STEP) return false;
    if (event->result == CHANNELS_RESULT_LIVE) return true;
    return event->result == CHANNELS_RESULT_UNKNOWN && event->step != CHANNELS_STEP_CONTAINER &&
           event->outcall_outcome != OUTCALL_OUTCOME_UNAUTHORIZED;
}

static void record_post_time(chan_sync_channel *chan, int64_t now_utc, const channels_ended *event) {
    if (now_utc <= 0 || !ended_may_be_public(event)) return;
    chan->last_post_utc = now_utc;
    chan->last_post_set = 1;
}

static bool ended_is_of_quota(const channels_ended *event) {
    return event->operation == CHANNELS_OP_CHECK && posting_media_id_zero(event->pub_id, CHANNELS_ID_BYTES);
}

static bool ended_tells_of_room(const channels_ended *event) {
    return event->result == CHANNELS_RESULT_QUEUE_BUSY && event->call == 0 &&
           posting_media_id_zero(event->pub_id, CHANNELS_ID_BYTES);
}

static void fold_room(chan_sync_channel *chan, uint16_t operation) {
    uint8_t kept = operation == CHANNELS_OP_SEND ? CHAN_NO_ROOM_FOLLOW : CHAN_NO_ROOM_SEND;
    chan->no_room &= kept;
    chan->room_hold_s = CHAN_SYNC_ROOM_HOLD_S;
}

static void record_ended_outcome(chan_sync_channel *chan, int64_t now_utc, const channels_ended *event, ev_bytes tail) {
    record_post_time(chan, now_utc, event);
    if (ended_is_ok(event->result)) record_success(chan, now_utc, event, tail);
    else if (event->result != CHANNELS_RESULT_QUEUE_BUSY) record_failure(chan, now_utc, event);
    if (ended_rearmed_token(event) && chan->refresh_used != 0 && chan->halted == 0) chan->refresh_used = 0;
    if (event->result == CHANNELS_RESULT_LIVE && !posting_media_id_zero(event->pub_id, CHANNELS_ID_BYTES)) {
        posting_media_quota_record_live(&chan->quota, now_utc, (chan->flags & CHAN_SYNC_FOLD_TWO_STEP_FLAG) != 0);
    }
}

static void refresh_waits_for_key(chan_sync_channel *chan, chan_sync_item *item) {
    chan->token_use_s = 0;
    chan->refresh_used = 0;
    chan->refresh_time_set = 0;
    if (chan->halted != 0) chan->refresh_pending = CHAN_SYNC_REFRESH_AFTER_STOP;
    free_item(item);
}

static void item_waits_for_key(chan_sync_item *item, const channels_ended *event) {
    item->call = 0;
    item->wait_s = 0;
    item->fresh = 0;
    item->phase = event->operation == CHANNELS_OP_CHECK ? CHAN_PHASE_UNKNOWN_WAIT : CHAN_PHASE_DUE;
    if (event->operation != CHANNELS_OP_CHECK && item->attempt > 0) item->attempt -= 1;
}

static void fold_ended_for_a_key(chan_sync_book *book, const channels_ended *event) {
    chan_sync_channel *chan = &book->channels[event->channel - 1];
    const uint32_t index = chan_sync_find_by_pub(book, event->pub_id);
    if (index == CHAN_SYNC_QUEUE_CAP || book->items[index].channel != event->channel) return;
    if (event->operation == CHANNELS_OP_TOKEN_REFRESH) refresh_waits_for_key(chan, &book->items[index]);
    else item_waits_for_key(&book->items[index], event);
}

static bool ended_apart(chan_sync_book *book, const channels_ended *event) {
    if (ended_tells_of_room(event)) {
        fold_room(&book->channels[event->channel - 1], event->operation);
        return true;
    }
    chan_sync_key_on_ended(book, event);
    if (event->call != 0 && event->call == book->channels[event->channel - 1].quota.call) {
        book->channels[event->channel - 1].quota.call = 0;
        return true;
    }
    if (!chan_sync_ended_for_a_key(event)) return false;
    fold_ended_for_a_key(book, event);
    return true;
}

void chan_sync_book_on_ended(chan_sync_book *book, const ev_head *head, const channels_ended *event, ev_bytes tail) {
    uint32_t index;
    chan_sync_channel *chan;
    if (!valid_channel(event->channel)) return;
    chan_sync_picture_on_ended(&book->pictures[event->channel - 1], event);
    chan = &book->channels[event->channel - 1];
    if (ended_apart(book, event)) return;
    record_ended_outcome(chan, (head == NULL ? 0 : posting_media_time_utc(head->time_us)), event, tail);
    fold_token(chan, event);
    if (ended_is_of_quota(event)) return;
    index = chan_sync_find_by_pub(book, event->pub_id);
    if (index == CHAN_SYNC_QUEUE_CAP) return;
    apply_ended_item(chan, &book->items[index], event, tail);
}
