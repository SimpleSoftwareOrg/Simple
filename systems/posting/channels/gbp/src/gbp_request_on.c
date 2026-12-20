#include <stddef.h>
#include <string.h>

#include "systems/posting/channels/gbp/src/gbp_glue.h"
#include "systems/posting/channels/gbp/src/gbp_request_part.h"

static void refuse_go(ev_out *out, const ev_head *head) {
    outcall_result result;
    channels_done_arg done;
    memset(&result, 0, sizeof result);
    memset(&done, 0, sizeof done);
    done.flags = CHANNELS_DONE_FLAG_NOT_SENT;
    result.go_seq = head->seq;
    result.outcome = OUTCALL_OUTCOME_REFUSED;
    memcpy(result.done_arg, &done, sizeof done);
    (void)gbp_emit_result(out, &result);
}

static core_str_t delete_ref_of(const outcall_go *event) {
    uint8_t ref_bytes = event->arg[offsetof(channels_call_arg, ref_bytes)];
    const unsigned char *ref_ptr = event->arg + offsetof(channels_call_arg, ref);
    if (ref_bytes == 0 || ref_bytes > CHANNELS_CALL_REF_MAX) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)ref_ptr, ref_bytes};
}

static gbp_req_reason build_templates(gbp_request_work *work, const outcall_go *event) {
    core_str_t post_ref = {NULL, 0};
    gbp_req_reason reason = gbp_req_check_go(event);
    if (reason != GBP_REQ_OK) return reason;
    if (event->operation == CHANNELS_OP_SEND || event->operation == CHANNELS_OP_EDIT) return GBP_REQ_NO_LOCAL_TIME;
    if (event->operation == CHANNELS_OP_DELETE) {
        post_ref = delete_ref_of(event);
        if (!gbp_req_safe_ref(post_ref)) return GBP_REQ_BAD_NAME;
    }
    memset(work, 0, sizeof *work);
    work->operation = event->operation;
    if (!gbp_req_path_template(work, (core_str_t){NULL, 0}, post_ref)) return GBP_REQ_TOO_LARGE;
    if (!gbp_req_auth_template(work) || !gbp_req_capture_template(work)) return GBP_REQ_TOO_LARGE;
    return gbp_req_body_template(work, event->operation == CHANNELS_OP_TOKEN_REFRESH) ? GBP_REQ_OK
                                                                                       : GBP_REQ_TOO_LARGE;
}

static gbp_request_work *work_of(ev_out *out) {
    uint32_t bytes = 0;
    gbp_request_work *work = ev_scratch(out, &bytes);
    if (work == NULL || bytes < sizeof *work) return NULL;
    return work;
}

void gbp_on_outcall_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    gbp_request_work *work = work_of(out);
    outcall_request fixed;
    unsigned char *tail;
    (void)view;
    if (work == NULL || build_templates(work, event) != GBP_REQ_OK) {
        refuse_go(out, head);
        return;
    }
    gbp_req_fixed_of(work, event, head->seq, &fixed);
    tail = gbp_emit_request(out, &fixed, gbp_req_tail_bytes(work));
    if (tail == NULL) return;
    gbp_req_tail_of(work, tail);
    ev_commit(out);
}
