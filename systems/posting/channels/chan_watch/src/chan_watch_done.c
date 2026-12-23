#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_watch/src/chan_watch_glue.h"

typedef struct chan_watch_done_ctx {
    chan_watch_after *after;
    chan_watch_item snapshot;
    chan_watch_parsed_done parsed;
    ev_out *out;
} chan_watch_done_ctx;

static void copy_done_remote(const channels_done_arg *arg, chan_watch_parsed_done *parsed) {
    uint8_t count = arg->remote_id_bytes;
    if (count > CHANNELS_DONE_REMOTE_ID_MAX) count = CHANNELS_DONE_REMOTE_ID_MAX;
    parsed->remote_bytes = count;
    if (count > 0) memcpy(parsed->remote_id, arg->remote_id, count);
}

static void classify_absent(const chan_watch_policy *policy, const chan_watch_item *item, chan_watch_parsed_done *parsed) {
    uint8_t count = item->absent_count;
    if (count < CHANNELS_CHECKS_MAX) count += 1;
    parsed->absent_count = count;
    parsed->action = count >= CHAN_WATCH_ABSENT_THRESHOLD ? CHAN_WATCH_ACT_GONE : CHAN_WATCH_ACT_ABSENT_FIRST;
    parsed->wait_s = count >= CHAN_WATCH_ABSENT_THRESHOLD ? 0 : policy->first_delay_s;
}

static void classify_ok_verdict(const chan_watch_policy *policy, const chan_watch_item *item,
                                const channels_done_arg *arg, chan_watch_parsed_done *parsed) {
    if (arg->check_verdict == CHANNELS_CHECK_PRESENT) {
        parsed->action = CHAN_WATCH_ACT_CONFIRMED;
        parsed->wait_s = policy->repeat_s;
        copy_done_remote(arg, parsed);
    } else if (arg->check_verdict == CHANNELS_CHECK_REJECTED_AFTER) {
        parsed->action = CHAN_WATCH_ACT_REJECTED_AFTER;
        parsed->error_code = arg->error_code;
        copy_done_remote(arg, parsed);
    } else if (arg->check_verdict == CHANNELS_CHECK_ABSENT) {
        classify_absent(policy, item, parsed);
    } else {
        parsed->action = CHAN_WATCH_ACT_RETRY;
        parsed->wait_s = chan_watch_backoff_s(CHAN_WATCH_RETRY_BASE_S, CHAN_WATCH_RETRY_CAP_S, item->error_count);
    }
}

static void classify_sight(const outcall_done *event, chan_watch_parsed_done *parsed) {
    if (event->outcome == OUTCALL_OUTCOME_OK) parsed->answered = 1;
    else if (event->outcome != OUTCALL_OUTCOME_LIMITED) parsed->blind = 1;
}

void chan_watch_classify_done(const chan_watch_policy *policy, const chan_watch_item *item, const outcall_done *event,
                         chan_watch_parsed_done *parsed) {
    channels_done_arg arg;
    memset(parsed, 0, sizeof *parsed);
    memcpy(&arg, event->done_arg, sizeof arg);
    classify_sight(event, parsed);
    parsed->http_status = event->http_status <= CHANNELS_HTTP_STATUS_MAX ? event->http_status : 0;
    if (event->outcome == OUTCALL_OUTCOME_LIMITED && event->attempts == 0) {
        parsed->action = CHAN_WATCH_ACT_QUEUE_BUSY;
        parsed->wait_s = CHAN_WATCH_BUSY_WAIT_S;
    } else if (event->outcome == OUTCALL_OUTCOME_LIMITED) {
        uint32_t wait_s = event->retry_after_s < CHAN_WATCH_RATE_MIN_S ? CHAN_WATCH_RATE_MIN_S : event->retry_after_s;
        parsed->action = CHAN_WATCH_ACT_RATE_LIMITED;
        parsed->wait_s = chan_watch_clamp_wait(wait_s);
    } else if (event->outcome == OUTCALL_OUTCOME_OK) {
        classify_ok_verdict(policy, item, &arg, parsed);
    } else {
        parsed->action = CHAN_WATCH_ACT_RETRY;
        parsed->wait_s = chan_watch_backoff_s(CHAN_WATCH_RETRY_BASE_S, CHAN_WATCH_RETRY_CAP_S, item->error_count);
    }
}

static void count_blind(chan_watch_item *item, const chan_watch_parsed_done *parsed) {
    if (parsed->answered != 0) item->blind_looks = 0;
    if (parsed->blind != 0 && item->blind_looks < UINT8_MAX) item->blind_looks += 1;
}

static void apply_confirmed_action(chan_watch_item *item, int64_t now_utc, const chan_watch_parsed_done *parsed) {
    item->state = CHAN_WATCH_STATE_CONFIRMED;
    item->confirmed_utc = now_utc;
    item->absent_count = 0;
    item->error_count = 0;
    item->wait_s = parsed->wait_s;
    item->fresh = 1;
    if (parsed->remote_bytes > 0) chan_watch_copy_remote_id(item, parsed->remote_id, parsed->remote_bytes);
}

static void apply_terminal_action(chan_watch_item *item, int64_t now_utc, const chan_watch_parsed_done *parsed) {
    item->wait_s = 0;
    item->fresh = 0;
    item->gone_utc = now_utc;
    if (parsed->action == CHAN_WATCH_ACT_GONE) {
        item->state = CHAN_WATCH_STATE_GONE;
        item->absent_count = parsed->absent_count;
        return;
    }
    item->state = CHAN_WATCH_STATE_REJECTED_AFTER;
    item->error_code = parsed->error_code;
    item->absent_count = 0;
    item->error_count = 0;
    if (parsed->remote_bytes > 0) chan_watch_copy_remote_id(item, parsed->remote_id, parsed->remote_bytes);
}

static void apply_wait_action(chan_watch_item *item, const chan_watch_parsed_done *parsed) {
    item->wait_s = parsed->wait_s;
    item->fresh = parsed->wait_s > 0 ? 1 : 0;
    if (parsed->action == CHAN_WATCH_ACT_ABSENT_FIRST) {
        item->absent_count = parsed->absent_count;
    } else if (parsed->action == CHAN_WATCH_ACT_RETRY) {
        item->absent_count = 0;
        if (item->error_count < UINT8_MAX) item->error_count += 1;
    }
}

static void apply_item_action(chan_watch_channel *chan, chan_watch_item *item, int64_t now_utc,
                              const chan_watch_parsed_done *parsed) {
    item->flying = 0;
    item->call = 0;
    count_blind(item, parsed);
    if (parsed->action == CHAN_WATCH_ACT_CONFIRMED) {
        apply_confirmed_action(item, now_utc, parsed);
    } else if (parsed->action == CHAN_WATCH_ACT_RATE_LIMITED) {
        if (parsed->wait_s > chan->wait_s) { chan->wait_s = parsed->wait_s; chan->fresh = 1; }
    } else if (parsed->action == CHAN_WATCH_ACT_GONE || parsed->action == CHAN_WATCH_ACT_REJECTED_AFTER) {
        apply_terminal_action(item, now_utc, parsed);
    } else {
        apply_wait_action(item, parsed);
    }
}

void chan_watch_apply_done_to_book(chan_watch_book *book, const ev_head *head, const outcall_done *event,
                              const chan_watch_parsed_done *parsed) {
    uint32_t index = chan_watch_find_flying_for_done(book, event);
    if (index == CHAN_WATCH_CAP) return;
    chan_watch_item *item = &book->items[index];
    chan_watch_channel *chan = &book->channels[item->channel - 1];
    apply_item_action(chan, item, chan_watch_time_utc(head), parsed);
}

static void emit_alert_for(chan_watch_done_ctx *ctx, uint8_t reason) {
    channels_alert alert;
    if (ctx->snapshot.alert_sent != 0) return;
    memset(&alert, 0, sizeof alert);
    memcpy(alert.pub_id, ctx->snapshot.pub_id, CHANNELS_ID_BYTES);
    alert.http_status = ctx->parsed.http_status;
    alert.channel = ctx->snapshot.channel;
    alert.reason = reason;
    alert.stopped = 0;
    if (chan_watch_emit_alert(ctx->out, &alert)) chan_watch_book_on_alert(&ctx->after->book, &ctx->after->head, &alert);
}

static void emit_blind_for(chan_watch_done_ctx *ctx) {
    channels_alert alert;
    if (ctx->parsed.blind == 0 || ctx->snapshot.blind_looks != CHAN_WATCH_BLIND_LOOKS - 1) return;
    memset(&alert, 0, sizeof alert);
    alert.failure_count = CHAN_WATCH_BLIND_LOOKS;
    alert.http_status = ctx->parsed.http_status;
    alert.channel = ctx->snapshot.channel;
    alert.reason = CHANNELS_ALERT_LOOK_FAILED;
    if (chan_watch_emit_alert(ctx->out, &alert)) chan_watch_book_on_alert(&ctx->after->book, &ctx->after->head, &alert);
}

static void emit_confirmed_for(chan_watch_done_ctx *ctx) {
    channels_confirmed event;
    const void *id_src = ctx->parsed.remote_bytes > 0 ? ctx->parsed.remote_id : ctx->snapshot.remote_id;
    uint16_t tail_len = ctx->parsed.remote_bytes > 0 ? ctx->parsed.remote_bytes : ctx->snapshot.remote_id_bytes;
    unsigned char *tail_dst;
    ev_bytes tail = {.bytes = id_src, .len = tail_len};
    memset(&event, 0, sizeof event);
    memcpy(event.pub_id, ctx->snapshot.pub_id, CHANNELS_ID_BYTES);
    event.confirmed_utc = chan_watch_time_utc(&ctx->after->head);
    event.remote_id_bytes = tail_len;
    event.channel = ctx->snapshot.channel;
    event.step = ctx->snapshot.step;
    tail_dst = chan_watch_emit_confirmed(ctx->out, &event, tail_len);
    if (tail_dst == NULL) return;
    if (tail_len > 0) memcpy(tail_dst, id_src, tail_len);
    ev_commit(ctx->out);
    chan_watch_book_on_confirmed(&ctx->after->book, &ctx->after->head, &event, tail);
}

static void emit_gone_for(chan_watch_done_ctx *ctx) {
    channels_gone event;
    memset(&event, 0, sizeof event);
    memcpy(event.pub_id, ctx->snapshot.pub_id, CHANNELS_ID_BYTES);
    event.gone_utc = chan_watch_time_utc(&ctx->after->head);
    event.channel = ctx->snapshot.channel;
    event.step = ctx->snapshot.step;
    event.absent_count = ctx->parsed.absent_count;
    if (chan_watch_emit_gone(ctx->out, &event)) {
        chan_watch_book_on_gone(&ctx->after->book, &ctx->after->head, &event);
        emit_alert_for(ctx, CHANNELS_ALERT_POST_GONE);
    }
}

static void emit_rejected_for(chan_watch_done_ctx *ctx) {
    channels_rejected_after event;
    const void *id_src = ctx->parsed.remote_bytes > 0 ? ctx->parsed.remote_id : ctx->snapshot.remote_id;
    uint16_t tail_len = ctx->parsed.remote_bytes > 0 ? ctx->parsed.remote_bytes : ctx->snapshot.remote_id_bytes;
    unsigned char *tail_dst;
    ev_bytes tail = {.bytes = id_src, .len = tail_len};
    memset(&event, 0, sizeof event);
    memcpy(event.pub_id, ctx->snapshot.pub_id, CHANNELS_ID_BYTES);
    event.rejected_utc = chan_watch_time_utc(&ctx->after->head);
    event.error_code = ctx->parsed.error_code;
    event.remote_id_bytes = tail_len;
    event.channel = ctx->snapshot.channel;
    event.step = ctx->snapshot.step;
    tail_dst = chan_watch_emit_rejected_after(ctx->out, &event, tail_len);
    if (tail_dst == NULL) return;
    if (tail_len > 0) memcpy(tail_dst, id_src, tail_len);
    ev_commit(ctx->out);
    chan_watch_book_on_rejected_after(&ctx->after->book, &ctx->after->head, &event, tail);
    emit_alert_for(ctx, CHANNELS_ALERT_REJECTED_AFTER);
}

static void emit_done_outcome(chan_watch_done_ctx *ctx) {
    if (ctx->parsed.action == CHAN_WATCH_ACT_CONFIRMED) emit_confirmed_for(ctx);
    else if (ctx->parsed.action == CHAN_WATCH_ACT_GONE) emit_gone_for(ctx);
    else if (ctx->parsed.action == CHAN_WATCH_ACT_REJECTED_AFTER) emit_rejected_for(ctx);
    else emit_blind_for(ctx);
}

void chan_watch_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out) {
    chan_watch_done_ctx ctx;
    chan_watch_policy policy;
    uint32_t index;
    ctx.after = chan_watch_begin(view, head, out);
    ctx.out = out;
    if (ctx.after == NULL || event->call == 0) return;
    if (event->service < 1 || event->service > CHANNELS_SERVICES_MAX) return;
    index = chan_watch_find_flying_for_done(&ctx.after->book, event);
    if (index == CHAN_WATCH_CAP) {
        if (chan_watch_free_reactor(&ctx.after->book, event)) chan_watch_wake_after_step(out);
        return;
    }
    ctx.snapshot = ctx.after->book.items[index];
    policy = chan_watch_policy_of(&ctx.after->book);
    chan_watch_classify_done(&policy, &ctx.snapshot, event, &ctx.parsed);
    chan_watch_apply_done_to_book(&ctx.after->book, head, event, &ctx.parsed);
    emit_done_outcome(&ctx);
    chan_watch_wake_after_step(out);
}
