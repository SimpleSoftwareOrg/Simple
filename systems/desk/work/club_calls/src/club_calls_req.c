#include <string.h>

#include "lib/fmt/jw/jw.h"
#include "systems/desk/work/club_calls/src/club_calls_internal.h"

static void club_calls_write_evidence(json_writer_t *writer, const club_calls_pending_report *report) {
    uint8_t count = report->head.evidence_count > WORK_CLUB_EVIDENCE_MAX ? WORK_CLUB_EVIDENCE_MAX : report->head.evidence_count;
    json_w_key(writer, core_str_from_cstr("evidence_hashes"));
    json_w_begin_array(writer);
    for (uint8_t index = 0u; index < count; index++) {
        char hex[64]; club_calls_hex_encode(report->evidence[index], WORK_CLUB_HASH_BYTES, hex);
        json_w_string(writer, (core_str_t){hex, 64u});
    }
    json_w_end_array(writer);
}

static const char *club_calls_fail_reason(uint8_t code) {
    static const char *const names[10] = {"", "blob missing", "blob hash mismatch", "blob length mismatch",
        "blob too large", "blob fetch failed", "text not typeable", "bad content", "media stage failed", "lease lost"};
    return code <= WORK_FAIL_MAX ? names[code] : "bad content";
}

static void club_calls_write_fail_reason(json_writer_t *writer, const club_calls_state *state, bool has_fd) {
    const club_calls_pending_report *report = &state->report;
    const char *reason = has_fd ? club_calls_fail_reason(state->fail_detail.fail_code) : club_calls_report_reason_text(&report->head);
    if (reason[0] != '\0') club_request_put_text(writer, "reason", core_str_from_cstr(reason));
    if (has_fd && state->fail_detail.fail_code == WORK_FAIL_TEXT_NOT_TYPEABLE) {
        json_w_key(writer, core_str_from_cstr("untypeable_count"));
        json_w_u64(writer, state->fail_detail.untypeable_count);
    }
}

static void club_calls_write_report_args(json_writer_t *writer, const club_calls_state *state) {
    const club_calls_pending_report *report = &state->report;
    bool has_fd = state->has_fail_detail != 0u && state->fail_detail.lease_seq == report->head.lease_seq &&
                  memcmp(state->fail_detail.job_id, report->head.job_id, WORK_CLUB_ID_BYTES) == 0;
    club_request_put_text(writer, "action", core_str_from_cstr("desk_report"));
    club_request_put_hash(writer, "job_id", report->head.job_id, WORK_CLUB_ID_BYTES);
    club_request_put_hash(writer, "pub_id", report->head.pub_id, WORK_CLUB_ID_BYTES);
    club_request_put_number(writer, "lease_seq", report->head.lease_seq);
    club_request_put_text(writer, "result", core_str_from_cstr(club_calls_result_name(report->head.result)));
    club_calls_write_fail_reason(writer, state, has_fd);
    json_w_key(writer, core_str_from_cstr("stop_reason"));
    json_w_u64(writer, report->head.result == WORK_CLUB_RES_FAILED ? WORK_CLUB_STOP_NONE : report->head.stop_reason);
    json_w_key(writer, core_str_from_cstr("submitted")); json_w_bool(writer, report->head.submitted != 0u);
    if (report->head.result == WORK_CLUB_RES_LIVE && report->head.url_bytes > 0u && report->head.url_bytes <= WORK_CLUB_URL_MAX)
        club_request_put_text(writer, "url", (core_str_t){report->url, report->head.url_bytes});
    club_calls_write_evidence(writer, report);
}

static void club_calls_write_args(json_writer_t *writer, const void *context) {
    const club_calls_req_in *input = context;
    const club_calls_state *state = input->state;
    if (input->event->operation == CLUB_OP_CLAIM) club_request_put_text(writer, "action", core_str_from_cstr("desk_claim"));
    else if (input->event->operation == CLUB_OP_REPORT) club_calls_write_report_args(writer, state);
    else {
        club_request_put_text(writer, "action", core_str_from_cstr("desk_renew"));
        club_request_put_hash(writer, "job_id", state->active_job.job_id, WORK_CLUB_ID_BYTES);
        club_request_put_number(writer, "lease_seq", state->active_job.lease_seq);
    }
}

static uint32_t club_calls_req_config_check(const club_calls_config *config) {
    if (config->configured == 0u) return OUTCALL_OUTCOME_NOT_CONFIGURED;
    if (config->host_bytes == 0u || config->host_bytes > WORK_CLUB_HOST_MAX) return OUTCALL_OUTCOME_NOT_CONFIGURED;
    return OUTCALL_OUTCOME_OK;
}

static uint32_t club_calls_req_precheck(const club_calls_req_in *input) {
    uint32_t config_check = club_calls_req_config_check(&input->state->config);
    if (config_check != OUTCALL_OUTCOME_OK) return config_check;
    if (input->event->service != CLUB_SERVICE || input->event->operation < CLUB_OP_CLAIM || input->event->operation > CLUB_OP_MAX) {
        return OUTCALL_OUTCOME_REFUSED;
    }
    if (input->event->operation == CLUB_OP_REPORT && input->state->has_report == 0u) return OUTCALL_OUTCOME_REFUSED;
    if (input->event->operation == CLUB_OP_RENEW && (input->state->has_active_job == 0u || input->state->active_job.lease_seq == 0u)) {
        return OUTCALL_OUTCOME_REFUSED;
    }
    return OUTCALL_OUTCOME_OK;
}

static club_request_call club_calls_req_call(const club_calls_req_in *input) {
    const club_calls_config *config = &input->state->config;
    return (club_request_call){
        .host = {config->host, config->host_bytes}, .path = {config->path, config->path_bytes},
        .secret_name = {config->secret_name, config->secret_name_bytes}, .event = input->event, .go_seq = input->head->seq,
        .write_args = club_calls_write_args, .context = input, .json_most = CLUB_REQ_JSON_MAX, .tail_most = CLUB_REQ_TAIL_MAX,
        .to_blob = input->event->operation == CLUB_OP_CLAIM ? 1u : 0u};
}

uint32_t club_calls_build_request(const club_calls_req_in *input, unsigned char *scratch, size_t scratch_bytes,
                                  club_calls_req_out *built) {
    club_request_call call; uint32_t check;
    if (built == NULL) return OUTCALL_OUTCOME_REFUSED;
    memset(&built->fixed, 0, sizeof built->fixed); built->tail_bytes = 0u;
    if (input == NULL || input->state == NULL || input->head == NULL || input->event == NULL ||
        scratch == NULL || scratch_bytes < CLUB_REQ_ARENA_BYTES) return OUTCALL_OUTCOME_REFUSED;
    check = club_calls_req_precheck(input);
    if (check != OUTCALL_OUTCOME_OK) return check;
    call = club_calls_req_call(input);
    return club_request_build(&call, scratch, built);
}
