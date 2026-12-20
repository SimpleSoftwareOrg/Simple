#include <string.h>

#include "systems/posting/channels/gbp/src/gbp_request_part.h"

uint32_t gbp_refuse_code(gbp_req_reason reason) {
    if (reason == GBP_REQ_OK) return CHANNELS_REFUSE_NONE;
    if (reason == GBP_REQ_UNSUPPORTED_OP) return CHANNELS_REFUSE_UNSUPPORTED_OP;
    if (reason == GBP_REQ_BAD_ARG || reason == GBP_REQ_BAD_SERVICE || reason == GBP_REQ_BAD_NAME) {
        return CHANNELS_REFUSE_BAD_ROUTE;
    }
    if (reason == GBP_REQ_TEXT_LIMIT || reason == GBP_REQ_TITLE_LIMIT || reason == GBP_REQ_MEDIA_LIMIT ||
        reason == GBP_REQ_TOO_LARGE) {
        return CHANNELS_REFUSE_OVER_LIMIT;
    }
    return CHANNELS_REFUSE_CONTENT_MISSING;
}

static gbp_request_work *work_in(gbp_request_scratch *scratch) {
    void *raw;
    gbp_request_work *work;
    if (scratch == NULL) return NULL;
    raw = scratch->bytes;
    work = raw;
    memset(work, 0, sizeof *work);
    return work;
}

static gbp_req_reason finish_work(gbp_request_work *work, const gbp_request_call *call, gbp_request_built *built) {
    bool is_refresh = work->operation == CHANNELS_OP_TOKEN_REFRESH;
    if (!gbp_req_auth_template(work) || !gbp_req_capture_template(work)) return GBP_REQ_TOO_LARGE;
    if (!gbp_req_body_template(work, is_refresh)) return GBP_REQ_TOO_LARGE;
    if (!gbp_req_emit_built(work, &call->outgoing, call->go_seq, built)) return GBP_REQ_TOO_LARGE;
    return GBP_REQ_OK;
}

static gbp_req_reason check_op(uint16_t want, const gbp_request_call *call, const void *scratch, const void *built) {
    if (call == NULL || scratch == NULL || built == NULL) return GBP_REQ_BAD_ARG;
    if (call->outgoing.service != GBP_SERVICE) return GBP_REQ_BAD_SERVICE;
    if (call->outgoing.operation != want) return GBP_REQ_UNSUPPORTED_OP;
    return GBP_REQ_OK;
}

static gbp_req_reason fill_post_body(gbp_request_work *work, const gbp_post_input *input) {
    gbp_req_reason reason = gbp_req_check_times(input, &work->start_local, &work->end_local);
    if (reason != GBP_REQ_OK) return reason;
    if (!core_buf_init(&work->text, work->text_room, sizeof work->text_room)) return GBP_REQ_TOO_LARGE;
    return gbp_req_write_post_json(input, &work->start_local, &work->end_local, &work->text);
}

static gbp_req_reason build_post_op(const gbp_request_call *call, const gbp_post_input *input,
                                    gbp_request_scratch *scratch, gbp_request_built *built) {
    uint16_t operation = call != NULL ? call->outgoing.operation : 0;
    gbp_req_reason reason = check_op(operation, call, scratch, built);
    gbp_request_work *work;
    if (reason != GBP_REQ_OK) return reason;
    reason = gbp_request_check_post(input, operation == CHANNELS_OP_EDIT);
    if (reason != GBP_REQ_OK) return reason;
    work = work_in(scratch);
    work->operation = operation;
    reason = fill_post_body(work, input);
    if (reason != GBP_REQ_OK) return reason;
    if (!gbp_req_path_template(work, input->remote_name, input->post_id_ref)) return GBP_REQ_TOO_LARGE;
    return finish_work(work, call, built);
}

gbp_req_reason gbp_request_build_send(const gbp_request_call *call, const gbp_post_input *input,
                                      gbp_request_scratch *scratch, gbp_request_built *built) {
    if (call == NULL || call->outgoing.operation != CHANNELS_OP_SEND) return GBP_REQ_UNSUPPORTED_OP;
    return build_post_op(call, input, scratch, built);
}

gbp_req_reason gbp_request_build_edit(const gbp_request_call *call, const gbp_post_input *input,
                                      gbp_request_scratch *scratch, gbp_request_built *built) {
    if (call == NULL || call->outgoing.operation != CHANNELS_OP_EDIT) return GBP_REQ_UNSUPPORTED_OP;
    return build_post_op(call, input, scratch, built);
}

gbp_req_reason gbp_request_build_delete(const gbp_request_call *call, core_str_t remote_name,
                                        gbp_request_scratch *scratch, gbp_request_built *built) {
    gbp_req_reason reason = check_op(CHANNELS_OP_DELETE, call, scratch, built);
    gbp_request_work *work;
    if (reason != GBP_REQ_OK) return reason;
    if (!gbp_valid_post_name(remote_name)) return GBP_REQ_BAD_NAME;
    work = work_in(scratch);
    work->operation = CHANNELS_OP_DELETE;
    if (!gbp_req_path_template(work, remote_name, (core_str_t){NULL, 0})) return GBP_REQ_TOO_LARGE;
    return finish_work(work, call, built);
}

gbp_req_reason gbp_request_build_check(const gbp_request_call *call, gbp_request_scratch *scratch,
                                       gbp_request_built *built) {
    gbp_req_reason reason = check_op(CHANNELS_OP_CHECK, call, scratch, built);
    gbp_request_work *work;
    if (reason != GBP_REQ_OK) return reason;
    work = work_in(scratch);
    work->operation = CHANNELS_OP_CHECK;
    if (!gbp_req_path_template(work, (core_str_t){NULL, 0}, (core_str_t){NULL, 0})) return GBP_REQ_TOO_LARGE;
    return finish_work(work, call, built);
}

gbp_req_reason gbp_request_build_refresh(const gbp_request_call *call, gbp_request_scratch *scratch,
                                         gbp_request_built *built) {
    gbp_req_reason reason = check_op(CHANNELS_OP_TOKEN_REFRESH, call, scratch, built);
    gbp_request_work *work;
    if (reason != GBP_REQ_OK) return reason;
    work = work_in(scratch);
    work->operation = CHANNELS_OP_TOKEN_REFRESH;
    if (!gbp_req_path_template(work, (core_str_t){NULL, 0}, (core_str_t){NULL, 0})) return GBP_REQ_TOO_LARGE;
    return finish_work(work, call, built);
}
