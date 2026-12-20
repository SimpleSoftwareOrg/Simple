#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/chan_sync/src/chan_sync_glue.h"

static bool flag_not_sent(uint8_t flags) {
    bool not_sent = (flags & CHANNELS_DONE_FLAG_NOT_SENT) != 0;
    bool exchanged = (flags & CHANNELS_DONE_FLAG_EXCHANGED) != 0;
    return not_sent && !exchanged;
}

static void copy_remote(const channels_done_arg *arg, chan_sync_parsed_done *parsed) {
    uint8_t count = arg->remote_id_bytes;
    if (count > CHANNELS_DONE_REMOTE_ID_MAX) count = CHANNELS_DONE_REMOTE_ID_MAX;
    parsed->remote_bytes = count;
    if (count > 0) memcpy(parsed->remote_id, arg->remote_id, count);
}

static void classify_ok_publish(const chan_sync_channel *chan, const chan_sync_item *item,
                                const channels_done_arg *arg, chan_sync_parsed_done *parsed) {
    bool two_step = (chan->flags & EDITORIAL_CHAN_TWO_STEP) != 0;
    if (two_step && item->step == CHANNELS_STEP_CONTAINER) {
        if (arg->remote_id_bytes == 0 || arg->remote_id_bytes > CHANNELS_CALL_REF_MAX) {
            parsed->result = CHANNELS_RESULT_UNKNOWN;
            parsed->reason = CHANNELS_UNKNOWN_BAD_ANSWER;
            return;
        }
        parsed->result = CHANNELS_RESULT_CONTAINER_READY;
        copy_remote(arg, parsed);
        return;
    }
    parsed->result = CHANNELS_RESULT_LIVE;
    copy_remote(arg, parsed);
}

static void classify_ok(const chan_sync_channel *chan, const chan_sync_item *item,
                        const channels_done_arg *arg, chan_sync_parsed_done *parsed) {
    if (item->operation == CHANNELS_OP_TOKEN_REFRESH) {
        parsed->result = (arg->flags & CHANNELS_DONE_FLAG_CAPTURED) != 0 ? CHANNELS_RESULT_REFRESHED
                                                                         : CHANNELS_RESULT_AUTH_REFUSED;
        return;
    }
    if (item->operation == CHANNELS_OP_CHECK) {
        uint8_t verdict = arg->check_verdict;
        parsed->verdict = (verdict >= CHANNELS_CHECK_PRESENT && verdict <= CHANNELS_CHECK_MAX)
                              ? verdict
                              : CHANNELS_CHECK_UNSURE;
        parsed->result = CHANNELS_RESULT_LIVE;
        copy_remote(arg, parsed);
        return;
    }
    classify_ok_publish(chan, item, arg, parsed);
}

static void classify_limited(const outcall_done *event, chan_sync_parsed_done *parsed) {
    uint32_t wait_s;
    if (event->attempts == 0) {
        parsed->result = CHANNELS_RESULT_QUEUE_BUSY;
        parsed->retryable = 1;
        parsed->wait_s = CHAN_SYNC_BUSY_WAIT_S;
        return;
    }
    wait_s = event->retry_after_s < CHAN_SYNC_RATE_MIN_S ? CHAN_SYNC_RATE_MIN_S : event->retry_after_s;
    parsed->result = CHANNELS_RESULT_RATE_LIMITED;
    parsed->wait_s = chan_sync_clamp_wait(wait_s);
}

static void classify_transport(const chan_sync_item *item, const outcall_done *event,
                               const channels_done_arg *arg, chan_sync_parsed_done *parsed) {
    bool is_5xx = event->http_status >= 500 && event->http_status <= 599;
    if (flag_not_sent(arg->flags) && !is_5xx) {
        parsed->result = CHANNELS_RESULT_RETRY;
        parsed->retryable = 1;
        parsed->wait_s = chan_sync_backoff_s(CHAN_SYNC_RETRY_BASE_S, CHAN_SYNC_RETRY_CAP_S, item->retry_count);
        return;
    }
    parsed->result = CHANNELS_RESULT_UNKNOWN;
    parsed->reason = event->outcome == OUTCALL_OUTCOME_LOST ? CHANNELS_UNKNOWN_LOST : CHANNELS_UNKNOWN_TIMEOUT;
    parsed->wait_s = chan_sync_clamp_wait(event->retry_after_s);
}

static void classify_unknown(uint8_t outcome, chan_sync_parsed_done *parsed) {
    parsed->result = CHANNELS_RESULT_UNKNOWN;
    if (outcome == OUTCALL_OUTCOME_LOST) parsed->reason = CHANNELS_UNKNOWN_LOST;
    else if (outcome == OUTCALL_OUTCOME_BAD_ANSWER) parsed->reason = CHANNELS_UNKNOWN_BAD_ANSWER;
    else parsed->reason = CHANNELS_UNKNOWN_RESTART;
}

static void classify_non_ok(const chan_sync_item *item, const outcall_done *event,
                            const channels_done_arg *arg, chan_sync_parsed_done *parsed) {
    if (event->outcome == OUTCALL_OUTCOME_LIMITED) {
        classify_limited(event, parsed);
    } else if (event->outcome == OUTCALL_OUTCOME_REFUSED || event->outcome == OUTCALL_OUTCOME_TOO_LARGE) {
        parsed->result = CHANNELS_RESULT_CONTENT_REFUSED;
    } else if (event->outcome == OUTCALL_OUTCOME_UNAUTHORIZED || event->outcome == OUTCALL_OUTCOME_NOT_CONFIGURED) {
        parsed->result = CHANNELS_RESULT_AUTH_REFUSED;
    } else if (event->outcome == OUTCALL_OUTCOME_UNREACHABLE || event->outcome == OUTCALL_OUTCOME_TIMEOUT) {
        classify_transport(item, event, arg, parsed);
    } else {
        classify_unknown(event->outcome, parsed);
    }
}

void chan_sync_classify_done(const chan_sync_channel *chan, const chan_sync_item *item, const outcall_done *event,
                             chan_sync_parsed_done *parsed) {
    channels_done_arg arg;
    memset(parsed, 0, sizeof *parsed);
    memcpy(&arg, event->done_arg, sizeof arg);
    parsed->http_status = event->http_status <= CHANNELS_HTTP_STATUS_MAX ? event->http_status : 0;
    if (event->outcome == OUTCALL_OUTCOME_OK) {
        classify_ok(chan, item, &arg, parsed);
        return;
    }
    classify_non_ok(item, event, &arg, parsed);
}
