#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/src/chan_sync_glue.h"
#include "systems/posting/channels/chan_whose/chan_whose.h"

static uint16_t done_u16(uint32_t value) {
    uint16_t out = 0;
    if (value <= UINT16_MAX) memcpy(&out, &value, sizeof out);
    return out;
}

typedef struct chan_sync_done_ctx {
    chan_sync_after *after;
    chan_sync_item item;
    const outcall_done *event;
    channels_done_arg arg;
    chan_sync_parsed_done parsed;
    int64_t helps_until;
    ev_out *out;
} chan_sync_done_ctx;

static uint32_t alert_count(const chan_sync_done_ctx *ctx, const chan_sync_channel *chan, uint8_t reason) {
    if (reason == CHANNELS_ALERT_UNKNOWN_GAVE_UP) return ctx->item.checks_done;
    return reason == CHANNELS_ALERT_REPEATED_FAILURE ? chan->fail_streak : 0;
}

static void emit_alert_and_fold(chan_sync_done_ctx *ctx, uint8_t reason) {
    channels_alert alert;
    const chan_sync_channel *chan = &ctx->after->book.channels[ctx->item.channel - 1];
    memset(&alert, 0, sizeof alert);
    memcpy(alert.pub_id, ctx->item.pub_id, CHANNELS_ID_BYTES);
    alert.failure_count = alert_count(ctx, chan, reason);
    alert.http_status = ctx->parsed.http_status;
    alert.channel = ctx->item.channel;
    alert.reason = reason;
    alert.stopped = reason == CHANNELS_ALERT_UNKNOWN_GAVE_UP ? 0 : 1;
    if (chan_sync_emit_alert(ctx->out, &alert)) {
        chan_sync_book_on_alert(&ctx->after->book, &ctx->after->head, &alert);
    }
}

static void emit_check_next(chan_sync_done_ctx *ctx, uint8_t check_num, uint8_t reason) {
    channels_check_wanted wanted;
    uint8_t step = check_num > 0 ? check_num : 1;
    step -= 1;
    memset(&wanted, 0, sizeof wanted);
    memcpy(wanted.pub_id, ctx->item.pub_id, CHANNELS_ID_BYTES);
    wanted.channel = ctx->item.channel;
    wanted.step = ctx->item.step;
    wanted.check_number = check_num;
    wanted.reason = reason != 0 ? reason : CHANNELS_UNKNOWN_RESTART;
    wanted.wait_s = chan_sync_backoff_s(CHAN_SYNC_CHECK_BASE_S, CHAN_SYNC_CHECK_CAP_S, step);
    if (chan_sync_emit_check_wanted(ctx->out, &wanted)) {
        chan_sync_book_on_check_wanted(&ctx->after->book, &ctx->after->head, &wanted);
    }
}

static void fill_ended(const chan_sync_done_ctx *ctx, channels_ended *ended) {
    memset(ended, 0, sizeof *ended);
    memcpy(ended->pub_id, ctx->item.pub_id, CHANNELS_ID_BYTES);
    ended->call = ctx->event->call;
    ended->wait_s = ctx->parsed.wait_s;
    ended->operation = ctx->item.operation;
    ended->attempt = ctx->event->attempts <= CHANNELS_ATTEMPTS_MAX ? ctx->event->attempts : CHANNELS_ATTEMPTS_MAX;
    ended->http_status = ctx->parsed.http_status;
    ended->remote_id_bytes = ctx->parsed.remote_bytes;
    ended->channel = ctx->item.channel;
    ended->result = ctx->parsed.result;
    ended->outcall_outcome = ctx->event->outcome <= OUTCALL_OUTCOME_MAX ? ctx->event->outcome : OUTCALL_OUTCOME_UNKNOWN;
    ended->reason = ctx->parsed.reason;
    ended->step = ctx->item.step;
    ended->retryable = ctx->parsed.retryable;
}

static uint32_t ended_tail_of(const chan_sync_done_ctx *ctx, const unsigned char **out_bytes) {
    if (ctx->parsed.remote_bytes != 0) {
        *out_bytes = (const unsigned char *)ctx->parsed.remote_id;
        return ctx->parsed.remote_bytes;
    }
    if ((ctx->item.operation == CHANNELS_OP_EDIT || ctx->item.operation == CHANNELS_OP_DELETE) &&
        ctx->item.container_bytes > 0) {
        *out_bytes = (const unsigned char *)ctx->item.container_id;
        return ctx->item.container_bytes;
    }
    *out_bytes = NULL;
    return 0;
}

static void emit_ended_and_fold(chan_sync_done_ctx *ctx) {
    channels_ended ended;
    const unsigned char *tail_src = NULL;
    uint32_t tail_len = ended_tail_of(ctx, &tail_src);
    unsigned char *tail_dst;
    ev_bytes tail = {.bytes = tail_src, .len = tail_len};
    fill_ended(ctx, &ended);
    ended.remote_id_bytes = done_u16(tail_len);
    tail_dst = chan_sync_emit_ended(ctx->out, &ended, tail_len);
    if (tail_dst == NULL) return;
    if (tail_len > 0) memcpy(tail_dst, tail_src, tail_len);
    ev_commit(ctx->out);
    chan_sync_book_on_ended(&ctx->after->book, &ctx->after->head, &ended, tail);
}

static bool carousel_item_id_valid(const chan_sync_done_ctx *ctx) {
    if (ctx->parsed.remote_bytes < 1 || ctx->parsed.remote_bytes > CHANNELS_CAROUSEL_ID_MAX) return false;
    return posting_media_container_id((const char *)ctx->parsed.remote_id, ctx->parsed.remote_bytes);
}

static void emit_carousel_item_ready(chan_sync_done_ctx *ctx, uint8_t total, uint8_t index) {
    channels_carousel_item_ready ready;
    unsigned char *tail_dst;
    ev_bytes tail;
    memset(&ready, 0, sizeof ready);
    memcpy(ready.pub_id, ctx->item.pub_id, CHANNELS_ID_BYTES);
    ready.channel = ctx->item.channel;
    ready.slot = index;
    ready.slot += 1u;
    ready.total = total;
    ready.container_id_bytes = ctx->parsed.remote_bytes;
    tail_dst = chan_sync_emit_carousel_item_ready(ctx->out, &ready, ctx->parsed.remote_bytes);
    if (tail_dst == NULL) return;
    if (ctx->parsed.remote_bytes > 0) memcpy(tail_dst, ctx->parsed.remote_id, ctx->parsed.remote_bytes);
    ev_commit(ctx->out);
    tail = (ev_bytes){.bytes = (const unsigned char *)ctx->parsed.remote_id, .len = ctx->parsed.remote_bytes};
    chan_sync_book_on_carousel_item_ready(&ctx->after->book, &ctx->after->head, &ready, tail);
}

static void fail_carousel_item(chan_sync_done_ctx *ctx) {
    ctx->parsed.result = CHANNELS_RESULT_UNKNOWN;
    ctx->parsed.reason = CHANNELS_UNKNOWN_BAD_ANSWER;
    ctx->parsed.retryable = 0;
    ctx->parsed.wait_s = 0;
    ctx->parsed.remote_bytes = 0;
}

static void emit_item_with_total(chan_sync_done_ctx *ctx, uint8_t total, uint8_t index) {
    if (!carousel_item_id_valid(ctx)) {
        fail_carousel_item(ctx);
        emit_ended_and_fold(ctx);
        if (chan_sync_find_by_pub(&ctx->after->book, ctx->item.pub_id) == CHAN_SYNC_QUEUE_CAP) {
            emit_alert_and_fold(ctx, CHANNELS_ALERT_UNKNOWN_GAVE_UP);
        }
        return;
    }
    ctx->parsed.result = CHANNELS_RESULT_CONTAINER_READY;
    emit_ended_and_fold(ctx);
    emit_carousel_item_ready(ctx, total, index);
}

static bool carousel_next_item(chan_sync_done_ctx *ctx, const chan_sync_channel *chan) {
    uint8_t total;
    uint8_t index;
    if ((chan->flags & EDITORIAL_CHAN_TWO_STEP) == 0 || ctx->item.stage == CHAN_STAGE_PUBLISH) return false;
    if (ctx->item.stage == CHAN_STAGE_FIRST) {
        total = ctx->parsed.media_count;
        index = 0;
    } else if (ctx->item.stage == CHAN_STAGE_CAROUSEL_ITEM) {
        total = ctx->item.carousel.total;
        index = ctx->item.carousel.done;
    } else {
        return false;
    }
    if (total < 2) return false;
    emit_item_with_total(ctx, total, index);
    return true;
}

static bool handle_check_present(chan_sync_done_ctx *ctx) {
    const chan_sync_channel *chan = &ctx->after->book.channels[ctx->item.channel - 1];
    if (ctx->item.step == CHANNELS_STEP_CONTAINER) {
        if (ctx->parsed.remote_bytes == 0 || ctx->parsed.remote_bytes > CHANNELS_CALL_REF_MAX) return false;
        if (carousel_next_item(ctx, chan)) return true;
        ctx->parsed.result = CHANNELS_RESULT_CONTAINER_READY;
    } else {
        ctx->parsed.result = CHANNELS_RESULT_LIVE;
    }
    emit_ended_and_fold(ctx);
    return true;
}

static char doubt_of(const chan_sync_done_ctx *ctx) {
    if ((ctx->arg.flags & CHANNELS_DONE_FLAG_TWO_FIT) != 0) return CHANNELS_DOUBT_TWO_FIT;
    return (ctx->arg.flags & CHANNELS_DONE_FLAG_LIST_GOES_ON) != 0 ? CHANNELS_DOUBT_LIST_GOES_ON : CHANNELS_DOUBT_NONE;
}

static void emit_check_doubt(chan_sync_done_ctx *ctx, char doubt) {
    channels_check_result check_res = {.remote_id_bytes = 1, .channel = ctx->item.channel, .step = ctx->item.step,
                                       .check_number = ctx->item.checks_done, .verdict = CHANNELS_CHECK_UNSURE};
    unsigned char *tail_dst;
    memcpy(check_res.pub_id, ctx->item.pub_id, CHANNELS_ID_BYTES);
    tail_dst = chan_sync_emit_check_result(ctx->out, &check_res, 1u);
    if (tail_dst == NULL) return;
    memcpy(tail_dst, &doubt, 1u);
    ev_commit(ctx->out);
}

static void emit_check_verdict_event(chan_sync_done_ctx *ctx, uint8_t next_check) {
    channels_check_result check_res;
    uint8_t verdict = ctx->parsed.verdict != 0 ? ctx->parsed.verdict : CHANNELS_CHECK_UNSURE;
    uint8_t tail_len = verdict == CHANNELS_CHECK_PRESENT ? ctx->parsed.remote_bytes : 0;
    unsigned char *tail_dst;
    ev_bytes tail = {.bytes = (const unsigned char *)ctx->parsed.remote_id, .len = tail_len};
    memset(&check_res, 0, sizeof check_res);
    memcpy(check_res.pub_id, ctx->item.pub_id, CHANNELS_ID_BYTES);
    check_res.channel = ctx->item.channel;
    check_res.step = ctx->item.step;
    check_res.check_number = next_check;
    check_res.verdict = verdict;
    check_res.remote_id_bytes = tail_len;
    tail_dst = chan_sync_emit_check_result(ctx->out, &check_res, tail_len);
    if (tail_dst == NULL) return;
    if (tail_len > 0) memcpy(tail_dst, ctx->parsed.remote_id, tail_len);
    ev_commit(ctx->out);
    chan_sync_book_on_check_result(&ctx->after->book, &ctx->after->head, &check_res, tail);
}

static void handle_check_absent(chan_sync_done_ctx *ctx) {
    ctx->parsed.result = CHANNELS_RESULT_RETRY;
    ctx->parsed.retryable = 1;
    ctx->parsed.wait_s = 0;
    ctx->parsed.remote_bytes = 0;
    emit_ended_and_fold(ctx);
}

static void handle_check_rejected(chan_sync_done_ctx *ctx) {
    ctx->parsed.result = CHANNELS_RESULT_CONTENT_REFUSED;
    ctx->parsed.reason = 0;
    ctx->parsed.retryable = 0;
    ctx->parsed.wait_s = 0;
    ctx->parsed.remote_bytes = 0;
    emit_ended_and_fold(ctx);
}

static bool look_fits(const chan_sync_done_ctx *ctx, uint32_t wait_s) {
    return chan_sync_look_fits(ctx->helps_until, posting_media_time_utc(ctx->after->head.time_us), wait_s);
}

static bool looks_again(const chan_sync_done_ctx *ctx, uint8_t looks) {
    if (looks >= CHAN_SYNC_CHECKS_MAX) return false;
    return look_fits(ctx, chan_sync_backoff_s(CHAN_SYNC_CHECK_BASE_S, CHAN_SYNC_CHECK_CAP_S, looks));
}

static bool verdict_settles(chan_sync_done_ctx *ctx, uint8_t verdict) {
    bool container = ctx->item.step == CHANNELS_STEP_CONTAINER;
    if (verdict == CHANNELS_CHECK_PRESENT) return handle_check_present(ctx);
    if (verdict == CHANNELS_CHECK_ABSENT && container) {
        handle_check_absent(ctx);
        return true;
    }
    if (verdict != CHANNELS_CHECK_REJECTED_AFTER || container) return false;
    handle_check_rejected(ctx);
    return true;
}

static void handle_check_verdict(chan_sync_done_ctx *ctx) {
    uint8_t next_check = ctx->item.checks_done;
    uint8_t verdict = ctx->parsed.verdict != 0 ? ctx->parsed.verdict : CHANNELS_CHECK_UNSURE;
    if (next_check < CHANNELS_CHECKS_MAX) next_check += 1;
    ctx->item.checks_done = next_check;
    if (verdict == CHANNELS_CHECK_UNSURE && doubt_of(ctx) != CHANNELS_DOUBT_NONE) {
        emit_alert_and_fold(ctx, CHANNELS_ALERT_UNKNOWN_GAVE_UP);
        emit_check_doubt(ctx, doubt_of(ctx));
        return;
    }
    emit_check_verdict_event(ctx, next_check);
    if (verdict_settles(ctx, verdict)) return;
    if (looks_again(ctx, next_check)) {
        uint8_t after_check = next_check;
        after_check += 1;
        emit_check_next(ctx, after_check, ctx->item.unknown_reason);
        return;
    }
    emit_alert_and_fold(ctx, CHANNELS_ALERT_UNKNOWN_GAVE_UP);
}

static uint8_t auth_alert_reason(uint8_t outcome) {
    return outcome == OUTCALL_OUTCOME_NOT_CONFIGURED ? CHANNELS_ALERT_NOT_CONFIGURED : CHANNELS_ALERT_AUTH_EXPIRED;
}

static bool refresh_wanted(const chan_sync_done_ctx *ctx, const chan_sync_channel *chan) {
    int64_t now_utc = posting_media_time_utc(ctx->after->head.time_us);
    if (ctx->item.operation == CHANNELS_OP_TOKEN_REFRESH) return false;
    if (chan->refresh_used != 0) return false;
    if (ctx->event->outcome != OUTCALL_OUTCOME_UNAUTHORIZED) return false;
    if ((ctx->arg.flags & CHANNELS_DONE_FLAG_REFRESH) == 0) return false;
    if (!chan_sync_refresh_floor_ok(chan, now_utc)) return false;
    return chan->service >= 1 && chan->service <= CHANNELS_SERVICES_MAX;
}

static bool refresh_may_wait(const outcall_done *event) {
    if (event->outcome == OUTCALL_OUTCOME_BAD_ANSWER) return event->http_status == 0;
    return event->outcome == OUTCALL_OUTCOME_UNREACHABLE || event->outcome == OUTCALL_OUTCOME_TIMEOUT ||
           event->outcome == OUTCALL_OUTCOME_LIMITED || event->outcome == OUTCALL_OUTCOME_UNKNOWN ||
           event->outcome == OUTCALL_OUTCOME_LOST;
}

static void handle_refresh_wait(chan_sync_done_ctx *ctx, const chan_sync_channel *chan) {
    uint8_t count = CHAN_SYNC_ALERT_STREAK;
    if (chan->fail_streak < CHAN_SYNC_ALERT_STREAK) memcpy(&count, &chan->fail_streak, sizeof count);
    if (ctx->event->outcome != OUTCALL_OUTCOME_LIMITED) {
        ctx->parsed.result = CHANNELS_RESULT_RETRY;
        ctx->parsed.wait_s = chan_sync_backoff_s(CHAN_SYNC_RETRY_BASE_S, CHAN_SYNC_RETRY_CAP_S, count);
    }
    ctx->parsed.reason = 0;
    ctx->parsed.retryable = 1;
    ctx->parsed.remote_bytes = 0;
    emit_ended_and_fold(ctx);
    if (chan->fail_streak >= CHAN_SYNC_ALERT_STREAK) emit_alert_and_fold(ctx, CHANNELS_ALERT_REPEATED_FAILURE);
}

static void handle_refresh_done(chan_sync_done_ctx *ctx) {
    const chan_sync_channel *chan = &ctx->after->book.channels[ctx->item.channel - 1];
    bool takes_token = chan_sync_takes_token(chan->service);
    if (ctx->parsed.result == CHANNELS_RESULT_REFRESHED) {
        if (takes_token) ctx->parsed.wait_s = posting_media_clamp_wait(ctx->arg.expires_in_s);
        emit_ended_and_fold(ctx);
        return;
    }
    if (takes_token && refresh_may_wait(ctx->event)) {
        handle_refresh_wait(ctx, chan);
        return;
    }
    ctx->parsed.result = CHANNELS_RESULT_AUTH_REFUSED;
    ctx->parsed.reason = 0;
    ctx->parsed.retryable = 0;
    ctx->parsed.wait_s = 0;
    ctx->parsed.remote_bytes = 0;
    emit_ended_and_fold(ctx);
    emit_alert_and_fold(ctx, auth_alert_reason(ctx->event->outcome));
}

static void mark_refresh_unknown(chan_sync_done_ctx *ctx) {
    ctx->parsed.result = CHANNELS_RESULT_UNKNOWN;
    ctx->parsed.reason = CHANNELS_UNKNOWN_BAD_ANSWER;
    ctx->parsed.retryable = 0;
    ctx->parsed.wait_s = 0;
}

static bool token_gone(const chan_sync_done_ctx *ctx, const chan_sync_channel *chan) {
    int64_t now_utc = posting_media_time_utc(ctx->after->head.time_us);
    if (ctx->event->outcome != OUTCALL_OUTCOME_NOT_CONFIGURED) return false;
    if (!chan_sync_takes_token(chan->service)) return false;
    return chan->refresh_used == 0 || chan_sync_refresh_floor_ok(chan, now_utc);
}

static void ask_token_again(chan_sync_done_ctx *ctx) {
    ctx->parsed.result = CHANNELS_RESULT_QUEUE_BUSY;
    ctx->parsed.wait_s = CHAN_SYNC_TOKEN_AGAIN_S;
    ctx->parsed.reason = 0;
    ctx->parsed.retryable = 1;
    ctx->parsed.remote_bytes = 0;
    emit_ended_and_fold(ctx);
}

static void handle_check_refused(chan_sync_done_ctx *ctx, const chan_sync_channel *chan) {
    if (refresh_wanted(ctx, chan)) {
        mark_refresh_unknown(ctx);
        emit_ended_and_fold(ctx);
        return;
    }
    emit_ended_and_fold(ctx);
    emit_alert_and_fold(ctx, auth_alert_reason(ctx->event->outcome));
}

static void handle_check_done(chan_sync_done_ctx *ctx) {
    const chan_sync_channel *chan = &ctx->after->book.channels[ctx->item.channel - 1];
    if (token_gone(ctx, chan)) {
        ask_token_again(ctx);
        return;
    }
    if (ctx->parsed.result == CHANNELS_RESULT_AUTH_REFUSED) {
        handle_check_refused(ctx, chan);
        return;
    }
    if (ctx->parsed.result == CHANNELS_RESULT_RATE_LIMITED || ctx->parsed.result == CHANNELS_RESULT_QUEUE_BUSY) {
        bool waits = ctx->parsed.result == CHANNELS_RESULT_QUEUE_BUSY || look_fits(ctx, ctx->parsed.wait_s);
        emit_ended_and_fold(ctx);
        if (!waits) emit_alert_and_fold(ctx, CHANNELS_ALERT_UNKNOWN_GAVE_UP);
        return;
    }
    if (ctx->event->outcome != OUTCALL_OUTCOME_OK) ctx->parsed.verdict = CHANNELS_CHECK_UNSURE;
    handle_check_verdict(ctx);
}

static void handle_publish_unknown(chan_sync_done_ctx *ctx, const chan_sync_channel *chan) {
    bool repeatable = ctx->item.operation != CHANNELS_OP_EDIT && ctx->item.operation != CHANNELS_OP_DELETE;
    bool checkable = repeatable && chan->outcome_class == EDITORIAL_CLASS_LISTING &&
                     ctx->item.checks_done < CHAN_SYNC_CHECKS_MAX;
    if ((chan->flags & EDITORIAL_CHAN_TWO_STEP) != 0 && ctx->item.step != CHANNELS_STEP_PUBLISH) {
        checkable = checkable && ctx->parsed.remote_bytes > 0;
    }
    if (checkable) {
        uint8_t next_check = ctx->item.checks_done;
        next_check += 1;
        emit_check_next(ctx, next_check, ctx->parsed.reason);
        return;
    }
    emit_alert_and_fold(ctx, CHANNELS_ALERT_UNKNOWN_GAVE_UP);
}

static void handle_refreshable_publish(chan_sync_done_ctx *ctx, const chan_sync_channel *chan) {
    mark_refresh_unknown(ctx);
    emit_ended_and_fold(ctx);
    handle_publish_unknown(ctx, chan);
}

static void handle_publish_after(chan_sync_done_ctx *ctx, const chan_sync_channel *chan) {
    if (ctx->parsed.result == CHANNELS_RESULT_AUTH_REFUSED) {
        emit_alert_and_fold(ctx, auth_alert_reason(ctx->event->outcome));
        return;
    }
    if (ctx->parsed.result == CHANNELS_RESULT_UNKNOWN) {
        handle_publish_unknown(ctx, chan);
        return;
    }
    if (chan->fail_streak >= CHAN_SYNC_ALERT_STREAK && chan->halted == 0) {
        emit_alert_and_fold(ctx, CHANNELS_ALERT_REPEATED_FAILURE);
    }
}

static void handle_publish_done(chan_sync_done_ctx *ctx) { channels_story_refused ref = {0}; uint32_t err = ctx->arg.error_code;
    const chan_sync_channel *chan = &ctx->after->book.channels[ctx->item.channel - 1];
    if (token_gone(ctx, chan)) {
        ask_token_again(ctx);
        return;
    }
    if (ctx->parsed.result == CHANNELS_RESULT_AUTH_REFUSED && refresh_wanted(ctx, chan)) {
        handle_refreshable_publish(ctx, chan);
        return;
    }
    if (ctx->parsed.result == CHANNELS_RESULT_CONTAINER_READY && carousel_next_item(ctx, chan)) return;
    emit_ended_and_fold(ctx);
    memcpy(ref.pub_id, ctx->item.pub_id, CHANNELS_ID_BYTES); ref.channel = ctx->item.channel; ref.reason = err == CHANNELS_REFUSE_STORY_NO_IMAGE ? 1u : 2u;
    if (ctx->arg.flags == CHANNELS_DONE_FLAG_NOT_SENT && (err - CHANNELS_REFUSE_STORY_NO_IMAGE) <= 1u) { (void)chan_sync_emit_refused(ctx->out, &ref); }
    handle_publish_after(ctx, chan);
}

static uint8_t find_quota_channel(const chan_sync_book *book, const outcall_done *event) {
    if (event->operation != CHANNELS_OP_CHECK) return 0;
    for (uint8_t channel = 1; channel <= CHANNELS_CHANNELS_MAX; channel++) {
        const chan_sync_channel *chan = &book->channels[channel - 1];
        if (chan->quota.call != 0 && chan->quota.call == event->call && chan->service == event->service) {
            return channel;
        }
    }
    return 0;
}

static uint32_t find_flying_for_done(const chan_sync_book *book, const outcall_done *event) {
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        const chan_sync_item *cand = &book->items[index];
        bool flying = cand->phase == CHAN_PHASE_IN_FLIGHT || cand->phase == CHAN_PHASE_CHECK_IN_FLIGHT;
        if (!flying || cand->channel < 1 || cand->channel > CHANNELS_CHANNELS_MAX) continue;
        if (cand->call != event->call || cand->operation != event->operation) continue;
        if (book->channels[cand->channel - 1].service == event->service) return index;
    }
    return CHAN_SYNC_QUEUE_CAP;
}

static void dispatch_done(const ev_view *view, chan_sync_done_ctx *ctx) {
    chan_whose_look look = {.content = chan_sync_read_content(view), .pub_id = ctx->item.pub_id};
    ctx->helps_until = chan_sync_helps_until(&ctx->after->book, &ctx->item, chan_whose_event_start(&look));
    memcpy(&ctx->arg, ctx->event->done_arg, sizeof ctx->arg);
    chan_sync_classify_done(&ctx->after->book.channels[ctx->item.channel - 1], &ctx->item, ctx->event, &ctx->parsed);
    if (ctx->item.operation == CHANNELS_OP_TOKEN_REFRESH) handle_refresh_done(ctx);
    else if (ctx->item.operation == CHANNELS_OP_CHECK) handle_check_done(ctx);
    else handle_publish_done(ctx);
}

static bool take_other_done(chan_sync_after *after, const outcall_done *event, ev_out *out) {
    uint8_t quota_channel = find_quota_channel(&after->book, event);
    if (quota_channel != 0) {
        chan_sync_quota_on_done(after, event, quota_channel, out);
    } else if (find_flying_for_done(&after->book, event) == CHAN_SYNC_QUEUE_CAP) {
        chan_sync_book_on_outcall_done(&after->book, &after->head, event);
    } else {
        return false;
    }
    return true;
}

void chan_sync_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    chan_sync_done_ctx ctx;
    ctx.after = chan_sync_begin(view, head, out);
    if (ctx.after == NULL || event->call == 0 || event->service < 1 || event->service > CHANNELS_SERVICES_MAX) return;
    if (!take_other_done(ctx.after, event, out)) {
        ctx.item = ctx.after->book.items[find_flying_for_done(&ctx.after->book, event)];
        ctx.event = event;
        ctx.out = out;
        dispatch_done(view, &ctx);
    }
    chan_sync_wake_after_step(out);
}
