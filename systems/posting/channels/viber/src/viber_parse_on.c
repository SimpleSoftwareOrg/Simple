#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/viber/src/viber_glue.h"
#include "systems/posting/channels/viber/src/viber_parse_part.h"

enum {
    DRV_ANSWERED = 0,
    DRV_UNREACHABLE = 1,
    DRV_TLS = 2,
    DRV_TIMEOUT = 3,
    DRV_TOO_LARGE = 4,
    DRV_BAD_ANSWER = 5,
    DRV_NO_SECRET = 6,
    DRV_BUSY = 7,
    DRV_NO_ROOM = 8,
    DRV_AGAIN = 9
};

static uint32_t clamp_retry_after(uint32_t raw_wait) {
    return raw_wait <= CHANNELS_WAIT_MAX_S ? raw_wait : CHANNELS_WAIT_MAX_S;
}

static uint32_t rate_limit_wait(uint32_t raw_wait) {
    uint32_t clamped = clamp_retry_after(raw_wait);
    return clamped < VIBER_RATE_LIMIT_WAIT_S ? VIBER_RATE_LIMIT_WAIT_S : clamped;
}

static void write_done_arg(outcall_result *out_result, const channels_done_arg *arg) {
    memcpy(out_result->done_arg, arg, sizeof *arg);
}

static uint8_t map_driver_outcome(uint8_t drv_outcome) {
    if (drv_outcome == DRV_UNREACHABLE || drv_outcome == DRV_TLS) return OUTCALL_OUTCOME_UNREACHABLE;
    if (drv_outcome == DRV_TIMEOUT) return OUTCALL_OUTCOME_TIMEOUT;
    if (drv_outcome == DRV_NO_SECRET) return OUTCALL_OUTCOME_NOT_CONFIGURED;
    if (drv_outcome == DRV_BUSY) return OUTCALL_OUTCOME_LIMITED;
    if (drv_outcome == DRV_TOO_LARGE || drv_outcome == DRV_BAD_ANSWER) return OUTCALL_OUTCOME_BAD_ANSWER;
    return OUTCALL_OUTCOME_UNKNOWN;
}

static uint8_t map_driver_exchanged(uint8_t drv_outcome, uint8_t raw_exchanged) {
    if (drv_outcome == DRV_NO_SECRET || drv_outcome == DRV_BUSY) return 0;
    if (drv_outcome == DRV_UNREACHABLE || drv_outcome == DRV_TLS || drv_outcome == DRV_TIMEOUT) {
        return raw_exchanged != 0 ? 1 : 0;
    }
    return 1;
}

static void fill_driver_failure(const outcall_answered *event, outcall_result *out_result, channels_done_arg *arg) {
    out_result->outcome = map_driver_outcome(event->outcome);
    out_result->exchanged = map_driver_exchanged(event->outcome, event->exchanged);
    arg->flags = out_result->exchanged != 0 ? CHANNELS_DONE_FLAG_EXCHANGED : CHANNELS_DONE_FLAG_NOT_SENT;
}

typedef struct viber_body_arg {
    core_str_t body;
    viber_parse_scratch *scratch;
    bool body_ok;
} viber_body_arg;

static void fill_http_200(const viber_body_arg *body_arg, outcall_result *out_result, channels_done_arg *arg) {
    viber_parsed parsed;
    out_result->exchanged = 1;
    arg->flags = CHANNELS_DONE_FLAG_EXCHANGED;
    if (!body_arg->body_ok) {
        out_result->outcome = OUTCALL_OUTCOME_BAD_ANSWER;
        return;
    }
    viber_parse_body(body_arg->body, body_arg->scratch, &parsed);
    out_result->outcome = parsed.outcome;
    out_result->retry_after_s = parsed.retry_after_s;
    arg->error_code = parsed.status_code;
    if (parsed.outcome == OUTCALL_OUTCOME_OK && parsed.token_bytes > 0) {
        arg->remote_id_bytes = parsed.token_bytes;
        memcpy(arg->remote_id, parsed.message_token, parsed.token_bytes);
    }
}

static void fill_http_answer(const outcall_answered *event, const viber_body_arg *body_arg,
                             outcall_result *out_result, channels_done_arg *arg) {
    uint16_t status = event->status <= CHANNELS_HTTP_STATUS_MAX ? event->status : 0;
    out_result->http_status = status;
    out_result->exchanged = 1;
    arg->flags = CHANNELS_DONE_FLAG_EXCHANGED;
    if (status == VIBER_HTTP_OK) {
        fill_http_200(body_arg, out_result, arg);
    } else if (status >= VIBER_HTTP_SERVER_MIN && status <= VIBER_HTTP_SERVER_MAX) {
        out_result->outcome = OUTCALL_OUTCOME_UNKNOWN;
        out_result->retry_after_s = clamp_retry_after(event->retry_after_s);
    } else if (status == VIBER_HTTP_TOO_MANY) {
        out_result->outcome = OUTCALL_OUTCOME_LIMITED;
        out_result->retry_after_s = rate_limit_wait(event->retry_after_s);
    } else if (status == VIBER_HTTP_UNAUTHORIZED || status == VIBER_HTTP_FORBIDDEN) {
        out_result->outcome = OUTCALL_OUTCOME_UNAUTHORIZED;
    } else {
        out_result->outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    }
}

void viber_parse_answered(const outcall_answered *event, core_str_t body, viber_parse_scratch *scratch,
                          outcall_result *out_result) {
    channels_done_arg arg;
    viber_body_arg body_arg = {body, scratch, body.ptr != NULL || body.len == 0};
    memset(out_result, 0, sizeof *out_result);
    memset(&arg, 0, sizeof arg);
    out_result->go_seq = event->go_seq;
    if (event->outcome == DRV_ANSWERED) {
        fill_http_answer(event, &body_arg, out_result, &arg);
    } else {
        fill_driver_failure(event, out_result, &arg);
    }
    write_done_arg(out_result, &arg);
}

static bool body_from_event(const ev_view *view, const outcall_answered *event, core_str_t *out_body) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    out_body->ptr = NULL;
    out_body->len = 0;
    if (event->in_blob != 0) {
        uint32_t blob_bytes = 0;
        const unsigned char *blob = ev_view_blob(view, event->blob_hash, &blob_bytes);
        if (blob == NULL || blob_bytes == 0) return false;
        out_body->ptr = (const char *)blob;
        out_body->len = blob_bytes;
        return true;
    }
    if (event->body_bytes > tail_bytes) return false;
    if (event->body_bytes > 0 && tail == NULL) return false;
    out_body->ptr = (const char *)tail;
    out_body->len = event->body_bytes;
    return true;
}

void viber_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out) {
    outcall_result result;
    core_str_t body;
    uint32_t bytes = 0;
    viber_parse_scratch *scratch = ev_scratch(out, &bytes);
    bool body_ok;
    (void)head;
    if (event->go_seq == 0 || scratch == NULL || bytes < sizeof(viber_parse_work)) return;
    body_ok = body_from_event(view, event, &body);
    if (!body_ok) {
        body.ptr = NULL;
        body.len = 1;
    }
    viber_parse_answered(event, body, scratch, &result);
    (void)viber_emit_result(out, &result);
}
