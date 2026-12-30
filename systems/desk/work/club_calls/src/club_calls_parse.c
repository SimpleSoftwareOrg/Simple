#include <string.h>

#include "lib/fmt/httpdef/httpdef.h"
#include "systems/desk/work/club_calls/src/club_calls_internal.h"

static uint8_t club_calls_map_driver_outcome(uint8_t outcome) {
    if (outcome >= OUTCALL_OUTCOME_UNREACHABLE && outcome <= OUTCALL_OUTCOME_NOT_CONFIGURED) return outcome;
    return OUTCALL_OUTCOME_UNKNOWN;
}

static uint8_t club_calls_map_http_status(uint16_t status) {
    if (status == HTTP_STATUS_UNAUTHORIZED || status == HTTP_STATUS_FORBIDDEN) return OUTCALL_OUTCOME_UNAUTHORIZED;
    if (status == HTTP_STATUS_TOO_MANY_REQUESTS) return OUTCALL_OUTCOME_LIMITED;
    if (status == HTTP_STATUS_CONTENT_TOO_LARGE) return OUTCALL_OUTCOME_TOO_LARGE;
    if (status >= HTTP_STATUS_SERVER_ERROR_FIRST && status <= HTTP_STATUS_LAST) return OUTCALL_OUTCOME_UNKNOWN;
    return status == HTTP_STATUS_OK ? OUTCALL_OUTCOME_OK : OUTCALL_OUTCOME_BAD_ANSWER;
}

static void club_calls_set_result(const outcall_answered_headers *event, uint8_t outcome, uint8_t exchanged,
                                  outcall_result *result) {
    memset(result, 0, sizeof *result);
    result->go_seq = event->go_seq;
    result->http_status = event->status <= OUTCALL_STATUS_MAX ? event->status : 0u;
    result->retry_after_s = event->retry_after_s <= OUTCALL_RETRY_AFTER_MAX ? event->retry_after_s : OUTCALL_RETRY_AFTER_MAX;
    result->outcome = outcome;
    result->exchanged = exchanged != 0u ? 1u : 0u;
}

static void club_calls_finish_inner(const outcall_answered_headers *event, const club_calls_done_arg *done,
                                    club_calls_parse_out *parsed) {
    if (done->verdict == CLUB_VERDICT_BAD_JOB) {
        club_calls_set_result(event, OUTCALL_OUTCOME_BAD_ANSWER, 1u, &parsed->result);
    } else if (done->verdict >= CLUB_VERDICT_LEASE_LOST && done->verdict <= CLUB_VERDICT_NOT_ALLOWED) {
        club_calls_set_result(event, OUTCALL_OUTCOME_REFUSED, 1u, &parsed->result);
    } else {
        club_calls_set_result(event, OUTCALL_OUTCOME_OK, 1u, &parsed->result);
        if (done->verdict == CLUB_VERDICT_JOB) parsed->has_job = 1u;
    }
    memcpy(parsed->result.done_arg, done, sizeof *done);
}

static void club_calls_finish_outer_error(const outcall_answered_headers *event, const club_calls_outer_out *outer,
                                          club_calls_parse_out *parsed) {
    club_calls_done_arg done = {0};
    done.verdict = outer->rpc_error != 0u ? outer->err_code : club_calls_classify_error(outer->text);
    if (done.verdict == CLUB_VERDICT_NOT_SENDABLE) {
        done.bad_detail = outer->rpc_error != 0u ? CLUB_WHY_OTHER : club_calls_refusal_why(outer->text);
    }
    club_calls_set_result(event, OUTCALL_OUTCOME_REFUSED, 1u, &parsed->result);
    memcpy(parsed->result.done_arg, &done, sizeof done);
}

static club_calls_inner_in club_calls_make_inner(const club_calls_parse_in *input, core_str_t text) {
    club_calls_inner_in inner = {.text = text, .scratch = input->scratch + CLUB_PARSE_TEXT_MAX,
                                 .scratch_cap = CLUB_PARSE_JSON_SCRATCH, .operation = input->operation};
    return inner;
}

static void club_calls_parse_body(const club_calls_parse_in *input, club_calls_parse_out *parsed) {
    club_calls_outer_out outer;
    club_calls_done_arg done = {0};
    club_calls_inner_in inner;
    if (!club_calls_json_parse_outer(input->body, input->scratch, CLUB_PARSE_TEXT_MAX, &outer)) {
        club_calls_set_result(input->event, OUTCALL_OUTCOME_BAD_ANSWER, 1u, &parsed->result);
        return;
    }
    if (outer.rpc_error != 0u || outer.is_error != 0u) {
        club_calls_finish_outer_error(input->event, &outer, parsed);
        return;
    }
    inner = club_calls_make_inner(input, outer.text);
    if (!club_calls_json_parse_inner(&inner, &done, &parsed->job)) {
        club_calls_set_result(input->event, OUTCALL_OUTCOME_BAD_ANSWER, 1u, &parsed->result);
        return;
    }
    club_calls_finish_inner(input->event, &done, parsed);
}

bool club_calls_parse_answer(const club_calls_parse_in *input, club_calls_parse_out *parsed) {
    uint8_t status_outcome;
    if (input == NULL || input->event == NULL || parsed == NULL) return false;
    memset(parsed, 0, sizeof *parsed);
    if (input->scratch == NULL || input->scratch_cap < CLUB_PARSE_WORK_BYTES ||
        input->operation < CLUB_OP_CLAIM || input->operation > CLUB_OP_MAX) return false;
    if (input->event->outcome != OUTCALL_OUTCOME_OK) {
        club_calls_set_result(input->event, club_calls_map_driver_outcome(input->event->outcome),
                              input->event->exchanged, &parsed->result);
        return true;
    }
    status_outcome = club_calls_map_http_status(input->event->status);
    if (status_outcome != OUTCALL_OUTCOME_OK) {
        club_calls_set_result(input->event, status_outcome, 1u, &parsed->result);
        return true;
    }
    club_calls_parse_body(input, parsed);
    return true;
}
