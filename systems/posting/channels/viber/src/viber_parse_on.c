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
    DRV_AGAIN = 9,
    DRV_KEY_LOCKED = 12,
    DRV_KEY_AWAY = 13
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

static uint8_t map_key_outcome(uint8_t drv_outcome) {
    if (drv_outcome == DRV_KEY_LOCKED) return OUTCALL_OUTCOME_KEY_LOCKED;
    if (drv_outcome == DRV_KEY_AWAY) return OUTCALL_OUTCOME_KEY_AWAY;
    return drv_outcome == DRV_NO_SECRET ? OUTCALL_OUTCOME_NOT_CONFIGURED : OUTCALL_OUTCOME_UNKNOWN;
}

static uint8_t map_driver_outcome(uint8_t drv_outcome) {
    if (drv_outcome == DRV_UNREACHABLE || drv_outcome == DRV_TLS) return OUTCALL_OUTCOME_UNREACHABLE;
    if (drv_outcome == DRV_TIMEOUT) return OUTCALL_OUTCOME_TIMEOUT;
    if (drv_outcome == DRV_BUSY) return OUTCALL_OUTCOME_LIMITED;
    if (drv_outcome == DRV_TOO_LARGE || drv_outcome == DRV_BAD_ANSWER) return OUTCALL_OUTCOME_BAD_ANSWER;
    return map_key_outcome(drv_outcome);
}

static uint8_t map_driver_exchanged(uint8_t drv_outcome, uint8_t raw_exchanged) {
    if (map_key_outcome(drv_outcome) != OUTCALL_OUTCOME_UNKNOWN || drv_outcome == DRV_BUSY) return 0;
    if (drv_outcome == DRV_UNREACHABLE || drv_outcome == DRV_TLS || drv_outcome == DRV_TIMEOUT) {
        return raw_exchanged != 0 ? 1 : 0;
    }
    return 1;
}

static void fill_driver_failure(const outcall_answered_headers *event, outcall_result *out_result, channels_done_arg *arg) {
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

static void fill_http_answer(const outcall_answered_headers *event, const viber_body_arg *body_arg,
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

void viber_parse_answered(const outcall_answered_headers *event, core_str_t body, viber_parse_scratch *scratch,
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

static bool body_from_event(const ev_view *view, const outcall_answered_headers *event, core_str_t *out_body) {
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

static const viber_go_slot *find_go(const viber_go_table *table, uint64_t go_seq) {
    if (table == NULL) return NULL;
    for (uint32_t idx = 0; idx < VIBER_GO_SLOTS; idx++) {
        const viber_go_slot *slot = &table->slots[idx];
        if (slot->used != 0 && slot->answered == 0 && slot->go_seq == go_seq) return slot;
    }
    return NULL;
}

void viber_gos_on_started(void *state, const ev_head *head, const ev_started *event) {
    viber_go_table *table = state;
    (void)head;
    (void)event;
    if (table != NULL) memset(table, 0, sizeof *table);
}

void viber_gos_on_go(void *state, const ev_head *head, const outcall_go *event) {
    viber_go_table *table = state;
    channels_call_arg arg;
    uint32_t idx;
    viber_go_slot *slot;
    if (table == NULL || head == NULL || event == NULL || event->service != VIBER_SERVICE) return;
    memcpy(&arg, event->arg, sizeof arg);
    idx = table->next_slot % VIBER_GO_SLOTS;
    slot = &table->slots[idx];
    memset(slot, 0, sizeof *slot);
    slot->go_seq = head->seq;
    memcpy(slot->pub_id, arg.pub_id, CHANNELS_ID_BYTES);
    slot->call = event->call;
    slot->operation = event->operation;
    slot->channel = arg.channel;
    slot->used = 1u;
    table->next_slot = (idx + 1u) % VIBER_GO_SLOTS;
}

static void mark_viber_answered(viber_go_table *table, uint64_t go_seq) {
    if (table == NULL) return;
    for (uint32_t idx = 0; idx < VIBER_GO_SLOTS; idx++) {
        if (table->slots[idx].used != 0 && table->slots[idx].go_seq == go_seq) {
            table->slots[idx].answered = 1u;
            return;
        }
    }
}

void viber_gos_on_answered(void *state, const ev_head *head, const outcall_answered_headers *event) {
    (void)head;
    if (event != NULL) mark_viber_answered(state, event->go_seq);
}

void viber_gos_on_result(void *state, const ev_head *head, const outcall_result *event) {
    (void)head;
    if (event != NULL) mark_viber_answered(state, event->go_seq);
}

void viber_gos_on_done(void *state, const ev_head *head, const outcall_done *event) {
    viber_go_table *table = state;
    (void)head;
    if (table == NULL || event == NULL || event->service != VIBER_SERVICE) return;
    for (uint32_t idx = 0; idx < VIBER_GO_SLOTS; idx++) {
        if (table->slots[idx].used != 0 && table->slots[idx].call == event->call &&
            table->slots[idx].operation == event->operation) {
            memset(&table->slots[idx], 0, sizeof table->slots[idx]);
            return;
        }
    }
}

static void emit_viber_refusal(ev_out *evout, const viber_go_slot *slot, const outcall_result *result,
                               viber_parse_work *work) {
    channels_refusal_text ref = {.go_seq = result->go_seq, .call = slot->call,
                                 .http_status = result->http_status, .channel = slot->channel};
    const viber_status_row *row = viber_status_row_of(work->parsed.status_code);
    uint8_t safe_len;
    unsigned char *tail;
    if (result->outcome != OUTCALL_OUTCOME_REFUSED || row == NULL) return;
    safe_len = channels_sanitize_refusal(row->sentence, strlen(row->sentence), work->safe_refusal);
    if (safe_len == 0) return;
    memcpy(ref.pub_id, slot->pub_id, CHANNELS_ID_BYTES);
    ref.text_bytes = safe_len;
    tail = viber_emit_refusal(evout, &ref, safe_len);
    if (tail == NULL) return;
    memcpy(tail, work->safe_refusal, safe_len);
    ev_commit(evout);
}

void viber_on_answered(const ev_view *evview, const ev_head *head, const outcall_answered_headers *event, ev_out *evout) {
    const viber_go_slot *slot = find_go(viber_read_gos(evview), event->go_seq);
    outcall_result result;
    core_str_t body;
    uint32_t bytes = 0;
    viber_parse_work *work = ev_scratch(evout, &bytes);
    void *scratch_room = work;
    (void)head;
    if (slot == NULL || work == NULL || bytes < sizeof(viber_parse_work)) return;
    if (!body_from_event(evview, event, &body)) { body.ptr = NULL; body.len = 1; }
    viber_parse_answered(event, body, scratch_room, &result);
    if (event->outcome == DRV_ANSWERED && event->status == VIBER_HTTP_OK && body.ptr != NULL) {
        viber_parse_body(body, scratch_room, &work->parsed);
        emit_viber_refusal(evout, slot, &result, work);
    }
    (void)viber_emit_result(evout, &result);
}
