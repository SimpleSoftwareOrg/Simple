#include <string.h>

#include "systems/posting/channels/telegram/src/telegram_glue.h"

static void refuse_go(ev_out *out, const ev_head *head, uint32_t reason) {
    outcall_result result;
    channels_done_arg done;
    memset(&result, 0, sizeof result);
    memset(&done, 0, sizeof done);
    done.error_code = reason;
    done.flags = CHANNELS_DONE_FLAG_NOT_SENT;
    result.go_seq = head->seq;
    result.outcome = OUTCALL_OUTCOME_REFUSED;
    result.exchanged = 0;
    memcpy(result.done_arg, &done, sizeof done);
    (void)telegram_emit_result(out, &result);
}

static void *prepare_scratch(ev_out *out, telegram_req_work *work, telegram_req_out *built) {
    uint32_t bytes = 0;
    unsigned char *room = ev_scratch(out, &bytes);
    size_t base = (size_t)TELEGRAM_REQ_ARENA_BYTES + (size_t)TELEGRAM_REQ_TAIL_BYTES;
    size_t need = base + sizeof(posting_content_view);
    if (room == NULL || bytes < need) return NULL;
    telegram_req_work_bind(work, room, TELEGRAM_REQ_ARENA_BYTES);
    memset(built, 0, sizeof *built);
    built->tail = room + TELEGRAM_REQ_ARENA_BYTES;
    built->tail_cap = TELEGRAM_REQ_TAIL_BYTES;
    return room + base;
}

static const posting_content_view *load_view(const ev_view *evview, const telegram_req_call *req, void *slot) {
    channels_call_arg arg;
    memcpy(&arg, req->event->arg, sizeof arg);
    const posting_content_call call = {.pub_id = arg.pub_id, .time_us = req->head->time_us, .operation = req->event->operation};
    if (!posting_content_lookup_to_call(telegram_read_content(evview), &call, slot)) return NULL;
    return slot;
}

static void finish_request(ev_out *out, const telegram_req_out *built) {
    unsigned char *tail = telegram_emit_request(out, &built->fixed, built->tail_bytes);
    if (tail == NULL) return;
    if (built->tail_bytes > 0) memcpy(tail, built->tail, built->tail_bytes);
    ev_commit(out);
}

void telegram_on_go(const ev_view *evview, const ev_head *head, const outcall_go *event, ev_out *out) {
    telegram_req_work work;
    telegram_req_out built;
    telegram_req_call call = {.head = head, .event = event};
    void *view_slot;
    uint32_t reason;
    if (event->service != TELEGRAM_SERVICE) return;
    view_slot = prepare_scratch(out, &work, &built);
    if (view_slot == NULL) { refuse_go(out, head, CHANNELS_REFUSE_OVER_LIMIT); return; }
    reason = telegram_request_build(load_view(evview, &call, view_slot), &call, &work, &built);
    if (reason != CHANNELS_REFUSE_NONE) { refuse_go(out, head, reason); return; }
    finish_request(out, &built);
}
