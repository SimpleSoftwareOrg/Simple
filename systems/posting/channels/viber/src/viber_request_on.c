#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/channels/viber/src/viber_glue.h"
#include "systems/posting/channels/viber/src/viber_request_part.h"

static viber_request_work *work_from_out(ev_out *out) {
    uint32_t bytes = 0;
    void *scratch = ev_scratch(out, &bytes);
    if (scratch == NULL || bytes < sizeof(viber_request_work)) return NULL;
    return scratch;
}

static void emit_refused(ev_out *out, const ev_head *head, uint32_t err_code) {
    outcall_result result;
    channels_done_arg done_arg;
    memset(&result, 0, sizeof result);
    memset(&done_arg, 0, sizeof done_arg);
    done_arg.flags = CHANNELS_DONE_FLAG_NOT_SENT;
    done_arg.error_code = err_code;
    result.go_seq = head->seq;
    result.outcome = OUTCALL_OUTCOME_REFUSED;
    result.exchanged = 0;
    memcpy(result.done_arg, &done_arg, sizeof done_arg);
    (void)viber_emit_result(out, &result);
}

static uint32_t prepare_request(const ev_view *evview, const ev_head *head, const outcall_go *event, viber_request_work *work) {
    channels_call_arg arg;
    const posting_content_view *loaded = NULL;
    uint32_t err;
    if (work == NULL) return CHANNELS_REFUSE_OVER_LIMIT;
    memset(work, 0, sizeof *work);
    memcpy(&arg, event->arg, sizeof arg);
    const posting_content_call call = {.pub_id = arg.pub_id, .time_us = head->time_us, .operation = event->operation};
    if (posting_content_lookup_to_call(viber_read_content(evview), &call, &work->view_room)) {
        loaded = &work->view_room;
    }
    err = viber_request_check_go(loaded, event, work);
    if (err != CHANNELS_REFUSE_NONE) return err;
    if (!viber_request_build_templates(work)) return CHANNELS_REFUSE_OVER_LIMIT;
    return CHANNELS_REFUSE_NONE;
}

static void emit_request(ev_out *out, const ev_head *head, const outcall_go *event,
                         const viber_request_work *work) {
    outcall_request_headers fixed;
    uint32_t tail_bytes = viber_request_tail_bytes(work);
    unsigned char *tail;
    viber_request_fill_fixed(work, head, event, &fixed);
    tail = viber_emit_request(out, &fixed, tail_bytes);
    if (tail == NULL) return;
    viber_request_write_tail(work, tail);
    ev_commit(out);
}

void viber_on_go(const ev_view *evview, const ev_head *head, const outcall_go *event, ev_out *out) {
    viber_request_work *work;
    uint32_t err;
    if (event->service != VIBER_SERVICE) return;
    work = work_from_out(out);
    err = prepare_request(evview, head, event, work);
    if (err != CHANNELS_REFUSE_NONE) { emit_refused(out, head, err); return; }
    emit_request(out, head, event, work);
}
