#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/src/chan_sync_glue.h"

enum { QUOTA_REF_BYTES = 5 };
static const char quota_ref[QUOTA_REF_BYTES] = "quota";
static const uint8_t quota_results[] = {
    CHANNELS_RESULT_LIVE, CHANNELS_RESULT_RATE_LIMITED, CHANNELS_RESULT_AUTH_REFUSED, CHANNELS_RESULT_RETRY
};

_Static_assert(POSTING_MEDIA_OUTCOME_OK == OUTCALL_OUTCOME_OK, "outcome ok matches");
_Static_assert(POSTING_MEDIA_OUTCOME_UNAUTHORIZED == OUTCALL_OUTCOME_UNAUTHORIZED, "outcome unauthorized matches");
_Static_assert(POSTING_MEDIA_OUTCOME_LIMITED == OUTCALL_OUTCOME_LIMITED, "outcome limited matches");
_Static_assert(POSTING_MEDIA_OUTCOME_NOT_CONFIGURED == OUTCALL_OUTCOME_NOT_CONFIGURED, "outcome not configured matches");

static bool valid_channel(uint8_t channel) {
    return channel >= 1 && channel <= CHANNELS_CHANNELS_MAX;
}

static void set_channel_wait(chan_sync_channel *chan, uint32_t wait_s, bool is_quota) {
    if (wait_s > chan->wait_s) {
        chan->wait_s = wait_s;
        chan->fresh = 1;
        chan->wait_is_quota = is_quota ? 1 : 0;
    } else if (wait_s == chan->wait_s && is_quota) {
        chan->wait_is_quota = 1;
    }
}

void chan_sync_book_on_quota_read(chan_sync_book *book, const ev_head *head, const channels_quota_read *event) {
    posting_media_quota_reading reading;
    chan_sync_channel *chan;
    uint32_t wait_s;
    (void)head;
    if (book == NULL || event == NULL || !valid_channel(event->channel)) return;
    chan = &book->channels[event->channel - 1];
    reading = (posting_media_quota_reading){event->used, event->total};
    wait_s = posting_media_quota_set_reading(&chan->quota, event->read_utc, &reading);
    if (wait_s > 0) {
        set_channel_wait(chan, wait_s, true);
        return;
    }
    if (chan->wait_is_quota != 0) {
        chan->wait_s = 0;
        chan->fresh = 0;
        chan->wait_is_quota = 0;
    }
}

static void quota_failed_reading(chan_sync_channel *chan, const channels_quota_failed *event) {
    posting_media_quota_clear(&chan->quota);
    if (event->result == CHANNELS_RESULT_AUTH_REFUSED) {
        chan->halted = 1;
        chan->halt_reason = event->outcall_outcome == OUTCALL_OUTCOME_NOT_CONFIGURED
                                ? CHANNELS_ALERT_NOT_CONFIGURED : CHANNELS_ALERT_AUTH_EXPIRED;
        return;
    }
    if (event->result == CHANNELS_RESULT_RATE_LIMITED) {
        set_channel_wait(chan, posting_media_clamp_wait(event->wait_s), false);
        return;
    }
    set_channel_wait(chan, event->wait_s > 0 ? posting_media_clamp_wait(event->wait_s) : CHAN_SYNC_RETRY_BASE_S,
                     true);
}

void chan_sync_book_on_quota_failed(chan_sync_book *book, const ev_head *head, const channels_quota_failed *event) {
    (void)head;
    if (book == NULL || event == NULL || !valid_channel(event->channel)) return;
    quota_failed_reading(&book->channels[event->channel - 1], event);
}

static void fill_quota_ended(const outcall_done *event, uint8_t channel, channels_ended *ended) {
    memset(ended, 0, sizeof *ended);
    ended->call = event->call;
    ended->operation = CHANNELS_OP_CHECK;
    ended->attempt = event->attempts <= CHANNELS_ATTEMPTS_MAX ? event->attempts : CHANNELS_ATTEMPTS_MAX;
    ended->http_status = event->http_status <= CHANNELS_HTTP_STATUS_MAX ? event->http_status : 0;
    ended->channel = channel;
    ended->step = CHANNELS_STEP_SINGLE;
    ended->outcall_outcome = event->outcome <= OUTCALL_OUTCOME_MAX ? event->outcome : OUTCALL_OUTCOME_UNKNOWN;
}

static void commit_quota_ended(chan_sync_after *after, channels_ended *ended, ev_out *out) {
    unsigned char *slot = chan_sync_emit_ended(out, ended, 0);
    if (slot == NULL) return;
    (void)slot;
    ev_commit(out);
    chan_sync_book_on_ended(&after->book, &after->head, ended, (ev_bytes){.bytes = NULL, .len = 0});
}

static void emit_quota_read_event(chan_sync_after *after, uint8_t channel, const channels_done_arg *arg,
                                  ev_out *out) {
    channels_quota_read read_event;
    memset(&read_event, 0, sizeof read_event);
    read_event.used = arg->error_code;
    read_event.total = arg->expires_in_s;
    read_event.read_utc = posting_media_time_utc(after->head.time_us);
    read_event.channel = channel;
    if (!chan_sync_emit_quota_read(out, &read_event)) return;
    chan_sync_book_on_quota_read(&after->book, &after->head, &read_event);
}

static void emit_quota_failed_event(chan_sync_after *after, const outcall_done *event, uint8_t channel,
                                    ev_out *out) {
    posting_media_quota_decision decision;
    channels_quota_failed failed;
    posting_media_quota_decide(event->outcome, event->retry_after_s, &decision);
    memset(&failed, 0, sizeof failed);
    failed.channel = channel;
    failed.result = quota_results[decision.action];
    failed.wait_s = decision.wait_s;
    failed.outcall_outcome = event->outcome <= OUTCALL_OUTCOME_MAX ? event->outcome : OUTCALL_OUTCOME_UNKNOWN;
    if (!chan_sync_emit_quota_failed(out, &failed)) return;
    chan_sync_book_on_quota_failed(&after->book, &after->head, &failed);
}

static uint8_t emit_quota_reply(chan_sync_after *after, const outcall_done *event, uint8_t channel, ev_out *out) {
    channels_done_arg arg;
    channels_ended ended;
    posting_media_quota_decision decision;
    memcpy(&arg, event->done_arg, sizeof arg);
    fill_quota_ended(event, channel, &ended);
    posting_media_quota_decide(event->outcome, event->retry_after_s, &decision);
    ended.result = quota_results[decision.action];
    ended.wait_s = decision.wait_s;
    ended.retryable = decision.retryable;
    if (decision.action == POSTING_MEDIA_QUOTA_OK) emit_quota_read_event(after, channel, &arg, out);
    else emit_quota_failed_event(after, event, channel, out);
    commit_quota_ended(after, &ended, out);
    return decision.alert;
}

static void emit_quota_alert(chan_sync_after *after, const outcall_done *event, uint8_t channel, ev_out *out) {
    channels_alert alert;
    memset(&alert, 0, sizeof alert);
    alert.http_status = event->http_status <= CHANNELS_HTTP_STATUS_MAX ? event->http_status : 0;
    alert.channel = channel;
    alert.reason = event->outcome == OUTCALL_OUTCOME_NOT_CONFIGURED ? CHANNELS_ALERT_NOT_CONFIGURED
                                                                    : CHANNELS_ALERT_AUTH_EXPIRED;
    alert.stopped = 1;
    if (chan_sync_emit_alert(out, &alert)) chan_sync_book_on_alert(&after->book, &after->head, &alert);
}

void chan_sync_quota_on_done(chan_sync_after *after, const outcall_done *event, uint8_t channel, ev_out *out) {
    if (emit_quota_reply(after, event, channel, out) != 0) emit_quota_alert(after, event, channel, out);
}

static void fill_quota_started(uint8_t channel, uint8_t service, uint32_t call, channels_started *started) {
    *started = (channels_started){.call = call, .operation = CHANNELS_OP_CHECK, .attempt = 1,
                                  .channel = channel, .service = service, .step = CHANNELS_STEP_SINGLE};
}

static void fill_quota_arg(uint8_t channel, const chan_sync_item *due, outcall_want *want) {
    channels_call_arg arg;
    memset(&arg, 0, sizeof arg);
    memcpy(arg.pub_id, due->pub_id, CHANNELS_ID_BYTES);
    arg.revision = due->revision;
    arg.attempt = 1;
    arg.channel = channel;
    arg.step = CHANNELS_STEP_SINGLE;
    arg.ref_bytes = QUOTA_REF_BYTES;
    memcpy(arg.ref, quota_ref, QUOTA_REF_BYTES);
    memcpy(want->arg, &arg, sizeof arg);
}

static void fill_quota_want(const chan_sync_channel *chan, uint32_t call, const chan_sync_item *due,
                            outcall_want *want) {
    memset(want, 0, sizeof *want);
    want->call = call;
    want->service = chan->service;
    want->operation = CHANNELS_OP_CHECK;
    want->budget_ms = CHAN_SYNC_BUDGET_MS;
    want->attempts_max = CHAN_SYNC_ATTEMPTS;
    fill_quota_arg(chan->channel, due, want);
}

bool chan_sync_start_quota(chan_sync_after *after, uint8_t channel, const chan_sync_item *due, ev_out *out) {
    const chan_sync_channel *chan = &after->book.channels[channel - 1];
    channels_started started;
    outcall_want want;
    uint32_t call = chan_sync_next_call_of(&after->book);
    fill_quota_started(channel, chan->service, call, &started);
    fill_quota_want(chan, call, due, &want);
    if (!chan_sync_emit_started(out, &started) || !chan_sync_emit_want(out, &want)) return false;
    chan_sync_book_on_started(&after->book, &after->head, &started);
    return true;
}
