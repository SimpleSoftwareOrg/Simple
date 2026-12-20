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

static bool prepare_scratch(ev_out *out, telegram_req_work *work, telegram_req_out *built) {
    uint32_t bytes = 0;
    unsigned char *room = ev_scratch(out, &bytes);
    size_t need = (size_t)TELEGRAM_REQ_ARENA_BYTES + (size_t)TELEGRAM_REQ_TAIL_BYTES;
    if (room == NULL || bytes < need) return false;
    telegram_req_work_bind(work, room, TELEGRAM_REQ_ARENA_BYTES);
    memset(built, 0, sizeof *built);
    built->tail = room + TELEGRAM_REQ_ARENA_BYTES;
    built->tail_cap = TELEGRAM_REQ_TAIL_BYTES;
    return true;
}

void telegram_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    telegram_req_work work;
    telegram_req_out built;
    telegram_req_call call = {.head = head, .event = event};
    unsigned char *tail;
    uint32_t reason;
    if (!prepare_scratch(out, &work, &built)) {
        refuse_go(out, head, TELEGRAM_REFUSE_NO_SCRATCH);
        return;
    }
    reason = telegram_request_build(telegram_read_content(view), &call, &work, &built);
    if (reason != TELEGRAM_REFUSE_NONE) {
        refuse_go(out, head, reason);
        return;
    }
    tail = telegram_emit_request(out, &built.fixed, built.tail_bytes);
    if (tail == NULL) return;
    if (built.tail_bytes > 0) memcpy(tail, built.tail, built.tail_bytes);
    ev_commit(out);
}
