#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/src/chan_sync_glue.h"

typedef struct chan_sync_done_ctx {
    chan_sync_after *after;
    chan_sync_item item;
    const outcall_done *event;
    channels_done_arg arg;
    chan_sync_parsed_done parsed;
    ev_out *out;
} chan_sync_done_ctx;

static void emit_alert_and_fold(chan_sync_done_ctx *ctx, uint8_t reason) {
    channels_alert alert;
    const chan_sync_channel *chan = &ctx->after->book.channels[ctx->item.channel - 1];
    memset(&alert, 0, sizeof alert);
    memcpy(alert.pub_id, ctx->item.pub_id, CHANNELS_ID_BYTES);
    alert.failure_count = reason == CHANNELS_ALERT_REPEATED_FAILURE ? chan->fail_streak : 0;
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

static void emit_ended_and_fold(chan_sync_done_ctx *ctx) {
    channels_ended ended;
    uint32_t tail_len = ctx->parsed.remote_bytes;
    unsigned char *tail_dst;
    ev_bytes tail = {.bytes = (const unsigned char *)ctx->parsed.remote_id, .len = tail_len};
    fill_ended(ctx, &ended);
    tail_dst = chan_sync_emit_ended(ctx->out, &ended, tail_len);
    if (tail_dst == NULL) return;
    if (tail_len > 0) memcpy(tail_dst, ctx->parsed.remote_id, tail_len);
    ev_commit(ctx->out);
    chan_sync_book_on_ended(&ctx->after->book, &ctx->after->head, &ended, tail);
}

static bool handle_check_present(chan_sync_done_ctx *ctx) {
    if (ctx->item.step == CHANNELS_STEP_CONTAINER) {
        if (ctx->parsed.remote_bytes == 0 || ctx->parsed.remote_bytes > CHANNELS_CALL_REF_MAX) return false;
        ctx->parsed.result = CHANNELS_RESULT_CONTAINER_READY;
    } else {
        ctx->parsed.result = CHANNELS_RESULT_LIVE;
    }
    emit_ended_and_fold(ctx);
    return true;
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

static void handle_check_verdict(chan_sync_done_ctx *ctx) {
    uint8_t next_check = ctx->item.checks_done;
    uint8_t verdict = ctx->parsed.verdict != 0 ? ctx->parsed.verdict : CHANNELS_CHECK_UNSURE;
    if (next_check < CHANNELS_CHECKS_MAX) next_check += 1;
    emit_check_verdict_event(ctx, next_check);
    if (verdict == CHANNELS_CHECK_PRESENT && handle_check_present(ctx)) return;
    if (verdict == CHANNELS_CHECK_ABSENT) { handle_check_absent(ctx); return; }
    if (next_check < CHAN_SYNC_CHECKS_MAX) {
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
    int64_t now_utc = chan_sync_time_utc(&ctx->after->head);
    if (ctx->item.operation == CHANNELS_OP_TOKEN_REFRESH) return false;
    if (chan->refresh_used != 0) return false;
    if (ctx->event->outcome != OUTCALL_OUTCOME_UNAUTHORIZED) return false;
    if ((ctx->arg.flags & CHANNELS_DONE_FLAG_REFRESH) == 0) return false;
    if (!chan_sync_refresh_floor_ok(chan, now_utc)) return false;
    return chan->service >= 1 && chan->service <= CHANNELS_SERVICES_MAX;
}

static void handle_refresh_done(chan_sync_done_ctx *ctx) {
    if (ctx->parsed.result == CHANNELS_RESULT_REFRESHED) {
        emit_ended_and_fold(ctx);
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

static void emit_unknown_follow_quiet(chan_sync_done_ctx *ctx, const chan_sync_channel *chan) {
    uint8_t next_check = ctx->item.checks_done;
    next_check += 1;
    if (chan->outcome_class != EDITORIAL_CLASS_LISTING || ctx->item.checks_done >= CHAN_SYNC_CHECKS_MAX) return;
    emit_check_next(ctx, next_check, ctx->parsed.reason);
}

static void mark_refresh_unknown(chan_sync_done_ctx *ctx) {
    ctx->parsed.result = CHANNELS_RESULT_UNKNOWN;
    ctx->parsed.reason = CHANNELS_UNKNOWN_BAD_ANSWER;
    ctx->parsed.retryable = 0;
    ctx->parsed.wait_s = 0;
}

static void handle_refreshable_publish(chan_sync_done_ctx *ctx, const chan_sync_channel *chan) {
    mark_refresh_unknown(ctx);
    emit_ended_and_fold(ctx);
    emit_unknown_follow_quiet(ctx, chan);
}

static void handle_check_done(chan_sync_done_ctx *ctx) {
    const chan_sync_channel *chan = &ctx->after->book.channels[ctx->item.channel - 1];
    if (ctx->parsed.result == CHANNELS_RESULT_AUTH_REFUSED) {
        if (refresh_wanted(ctx, chan)) {
            mark_refresh_unknown(ctx);
            emit_ended_and_fold(ctx);
            return;
        }
        emit_ended_and_fold(ctx);
        emit_alert_and_fold(ctx, auth_alert_reason(ctx->event->outcome));
        return;
    }
    if (ctx->parsed.result == CHANNELS_RESULT_RATE_LIMITED || ctx->parsed.result == CHANNELS_RESULT_QUEUE_BUSY) {
        emit_ended_and_fold(ctx);
        return;
    }
    if (ctx->event->outcome != OUTCALL_OUTCOME_OK) ctx->parsed.verdict = CHANNELS_CHECK_UNSURE;
    handle_check_verdict(ctx);
}

static void handle_publish_unknown(chan_sync_done_ctx *ctx, const chan_sync_channel *chan) {
    if (chan->outcome_class == EDITORIAL_CLASS_LISTING && ctx->item.checks_done < CHAN_SYNC_CHECKS_MAX) {
        uint8_t next_check = ctx->item.checks_done;
        next_check += 1;
        emit_check_next(ctx, next_check, ctx->parsed.reason);
        return;
    }
    emit_alert_and_fold(ctx, CHANNELS_ALERT_UNKNOWN_GAVE_UP);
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

static void handle_publish_done(chan_sync_done_ctx *ctx) {
    const chan_sync_channel *chan = &ctx->after->book.channels[ctx->item.channel - 1];
    if (ctx->parsed.result == CHANNELS_RESULT_AUTH_REFUSED && refresh_wanted(ctx, chan)) {
        handle_refreshable_publish(ctx, chan);
        return;
    }
    emit_ended_and_fold(ctx);
    handle_publish_after(ctx, chan);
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

void chan_sync_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    chan_sync_done_ctx ctx;
    uint32_t index;
    ctx.after = chan_sync_begin(view, head, out);
    if (ctx.after == NULL || event->call == 0 || event->service < 1 || event->service > CHANNELS_SERVICES_MAX) return;
    index = find_flying_for_done(&ctx.after->book, event);
    if (index == CHAN_SYNC_QUEUE_CAP) return;
    ctx.item = ctx.after->book.items[index];
    ctx.event = event;
    ctx.out = out;
    memcpy(&ctx.arg, event->done_arg, sizeof ctx.arg);
    chan_sync_classify_done(&ctx.after->book.channels[ctx.item.channel - 1], &ctx.item, event, &ctx.parsed);
    if (ctx.item.operation == CHANNELS_OP_TOKEN_REFRESH) handle_refresh_done(&ctx);
    else if (ctx.item.operation == CHANNELS_OP_CHECK) handle_check_done(&ctx);
    else handle_publish_done(&ctx);
    chan_sync_wake_after_step(out);
}
