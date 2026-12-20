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

static uint32_t prepare_request(const ev_view *view, const outcall_go *event, viber_request_work *work) {
    uint32_t err;
    if (work == NULL) return VIBER_ERR_BODY_TOO_LARGE;
    memset(work, 0, sizeof *work);
    err = viber_request_check_go(viber_read_config(view), viber_read_draft(view), event, work);
    if (err != VIBER_ERR_NONE) return err;
    if (!viber_request_build_templates(work)) return VIBER_ERR_BODY_TOO_LARGE;
    return VIBER_ERR_NONE;
}

void viber_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    viber_request_work *work = work_from_out(out);
    outcall_request fixed;
    unsigned char *tail;
    uint32_t err = prepare_request(view, event, work);
    if (err != VIBER_ERR_NONE) {
        emit_refused(out, head, err);
        return;
    }
    viber_request_fill_fixed(work, head, event, &fixed);
    tail = viber_emit_request(out, &fixed, viber_request_tail_bytes(work));
    if (tail == NULL) return;
    viber_request_write_tail(work, tail);
    ev_commit(out);
}
