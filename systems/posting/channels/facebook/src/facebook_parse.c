#include "systems/posting/channels/facebook/src/facebook_parse_priv.h"

#include <string.h>

#include "lib/fmt/httpdef/httpdef.h"

static uint32_t clamp_wait(uint32_t retry_after_s, bool use_rate_default) {
    uint32_t wait_s = retry_after_s;
    if (use_rate_default && wait_s < FACEBOOK_RATE_DEFAULT_WAIT_S) wait_s = FACEBOOK_RATE_DEFAULT_WAIT_S;
    if (wait_s > FACEBOOK_WAIT_MAX_S) wait_s = FACEBOOK_WAIT_MAX_S;
    return wait_s;
}

static uint8_t done_flag_for(uint8_t exchanged) {
    if (exchanged != 0) return CHANNELS_DONE_FLAG_EXCHANGED;
    return CHANNELS_DONE_FLAG_NOT_SENT;
}

static void finish_result(const facebook_parse_input *input, uint8_t outcome, uint32_t wait_s,
                          facebook_parse_output *reply) {
    reply->result.go_seq = input->go_seq;
    reply->result.retry_after_s = clamp_wait(wait_s, false);
    reply->result.http_status = input->http_status <= CHANNELS_HTTP_STATUS_MAX ? input->http_status : 0u;
    reply->result.outcome = outcome;
    memcpy(reply->result.done_arg, &reply->done_arg, sizeof reply->done_arg);
}

static void copy_error_info(const facebook_error_info *info, facebook_parse_output *reply) {
    reply->done_arg.error_code = info->code;
    reply->error_message_bytes = info->msg_bytes;
    if (info->msg_bytes > 0) memcpy(reply->error_message, info->msg, info->msg_bytes);
}

static void mark_check_unsure(const facebook_parse_input *input, facebook_parse_output *reply) {
    if (input->operation == CHANNELS_OP_CHECK) reply->done_arg.check_verdict = CHANNELS_CHECK_UNSURE;
}

static uint8_t map_key_outcome(uint8_t driver_outcome) {
    if (driver_outcome == FACEBOOK_DRIVER_KEY_LOCKED) return OUTCALL_OUTCOME_KEY_LOCKED;
    if (driver_outcome == FACEBOOK_DRIVER_KEY_AWAY) return OUTCALL_OUTCOME_KEY_AWAY;
    return driver_outcome == FACEBOOK_DRIVER_NO_SECRET ? OUTCALL_OUTCOME_NOT_CONFIGURED : OUTCALL_OUTCOME_UNKNOWN;
}

static uint8_t map_non_sent_driver(uint8_t driver_outcome, uint8_t *flags, uint8_t *exch_out) {
    const uint8_t key_outcome = map_key_outcome(driver_outcome);
    if (key_outcome != OUTCALL_OUTCOME_UNKNOWN) {
        *flags = CHANNELS_DONE_FLAG_NOT_SENT;
        *exch_out = 0u;
        return key_outcome;
    }
    if (driver_outcome == FACEBOOK_DRIVER_BUSY) return OUTCALL_OUTCOME_LIMITED;
    *flags = CHANNELS_DONE_FLAG_EXCHANGED;
    *exch_out = 1u;
    return OUTCALL_OUTCOME_UNKNOWN;
}

static uint8_t map_sent_or_bad(uint8_t driver_outcome, uint8_t exchanged, uint8_t *flags) {
    if (driver_outcome == FACEBOOK_DRIVER_TOO_LARGE || driver_outcome == FACEBOOK_DRIVER_NO_ROOM) {
        return exchanged != 0 ? OUTCALL_OUTCOME_UNKNOWN : OUTCALL_OUTCOME_TOO_LARGE;
    }
    if (driver_outcome == FACEBOOK_DRIVER_BAD_ANSWER) {
        *flags = exchanged != 0 ? CHANNELS_DONE_FLAG_EXCHANGED : 0u;
        return OUTCALL_OUTCOME_BAD_ANSWER;
    }
    return OUTCALL_OUTCOME_MAX + 1u;
}

static uint8_t map_driver_outcome(uint8_t driver_outcome, uint8_t exchanged, uint8_t *flags, uint8_t *exch_out) {
    uint8_t mapped;
    *flags = done_flag_for(exchanged);
    *exch_out = exchanged != 0 ? 1u : 0u;
    if (driver_outcome == FACEBOOK_DRIVER_UNREACHABLE || driver_outcome == FACEBOOK_DRIVER_TLS) {
        return exchanged != 0 ? OUTCALL_OUTCOME_UNKNOWN : OUTCALL_OUTCOME_UNREACHABLE;
    }
    if (driver_outcome == FACEBOOK_DRIVER_TIMEOUT) return OUTCALL_OUTCOME_TIMEOUT;
    mapped = map_sent_or_bad(driver_outcome, exchanged, flags);
    if (mapped <= OUTCALL_OUTCOME_MAX) return mapped;
    return map_non_sent_driver(driver_outcome, flags, exch_out);
}

static void parse_driver_failure(const facebook_parse_input *input, facebook_parse_output *reply) {
    uint8_t flags = 0u;
    uint8_t exchanged = 0u;
    uint8_t outcome = map_driver_outcome(input->driver_outcome, input->exchanged, &flags, &exchanged);
    reply->done_arg.flags = flags;
    reply->result.exchanged = exchanged;
    mark_check_unsure(input, reply);
    finish_result(input, outcome, input->retry_after_s, reply);
}

static bool is_rate_error(uint32_t code) {
    return code == FACEBOOK_ERR_RATE_APP || code == FACEBOOK_ERR_RATE_USER || code == FACEBOOK_ERR_RATE_PAGE ||
           code == FACEBOOK_ERR_RATE_CUSTOM || code == FACEBOOK_ERR_RATE_PAGE_CALLS;
}

static bool is_missing_right(const facebook_error_info *info) {
    if (info->code == FACEBOOK_ERR_API_UNKNOWN_1) return info->subcode == FACEBOOK_SUBCODE_NO_PAGE_RIGHT;
    return info->code == FACEBOOK_ERR_CAPABILITY || info->code == FACEBOOK_ERR_PERMISSION ||
           (info->code >= FACEBOOK_ERR_PERM_FIRST && info->code <= FACEBOOK_ERR_PERM_LAST);
}

static bool is_bad_token(uint32_t code) {
    return code == FACEBOOK_ERR_TOKEN || code == FACEBOOK_ERR_SESSION || code == FACEBOOK_ERR_SIGNATURE;
}

static bool is_refused_content(uint32_t code) {
    static const uint32_t refused[] = {FACEBOOK_ERR_PARAM, FACEBOOK_ERR_IMAGE, FACEBOOK_ERR_POLICY, FACEBOOK_ERR_LINK};
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        if (code == refused[index]) return true;
    }
    return false;
}

static bool changes_a_post(uint16_t operation) {
    return operation == CHANNELS_OP_EDIT || operation == CHANNELS_OP_DELETE;
}

static uint8_t classify_error_code(const facebook_error_info *info, const facebook_parse_input *input, uint32_t *wait_s) {
    *wait_s = 0u;
    if (is_bad_token(info->code)) return OUTCALL_OUTCOME_UNAUTHORIZED;
    if (is_missing_right(info)) return changes_a_post(input->operation) ? OUTCALL_OUTCOME_REFUSED : OUTCALL_OUTCOME_UNAUTHORIZED;
    if (is_rate_error(info->code)) {
        *wait_s = clamp_wait(input->retry_after_s, true);
        return OUTCALL_OUTCOME_LIMITED;
    }
    if (is_refused_content(info->code)) return OUTCALL_OUTCOME_REFUSED;
    if (info->code == FACEBOOK_ERR_DUPLICATE && changes_a_post(input->operation)) return OUTCALL_OUTCOME_REFUSED;
    return OUTCALL_OUTCOME_UNKNOWN;
}

static void finish_4xx(const facebook_parse_input *input, const facebook_error_info *info,
                       facebook_parse_output *reply) {
    uint32_t wait_s = 0u;
    uint8_t outcome;
    copy_error_info(info, reply);
    outcome = classify_error_code(info, input, &wait_s);
    if (outcome == OUTCALL_OUTCOME_UNKNOWN) mark_check_unsure(input, reply);
    finish_result(input, outcome, wait_s, reply);
}

static void parse_4xx(const facebook_parse_input *input, facebook_parse_work *work, facebook_parse_output *reply) {
    facebook_error_info info;
    reply->done_arg.flags = CHANNELS_DONE_FLAG_EXCHANGED;
    reply->result.exchanged = 1u;
    if (input->http_status == HTTP_STATUS_TOO_MANY_REQUESTS) {
        mark_check_unsure(input, reply);
        finish_result(input, OUTCALL_OUTCOME_LIMITED, clamp_wait(input->retry_after_s, true), reply);
        return;
    }
    if (!facebook_parse_error_body(work, input->body, &info)) {
        mark_check_unsure(input, reply);
        finish_result(input, OUTCALL_OUTCOME_BAD_ANSWER, 0u, reply);
        return;
    }
    finish_4xx(input, &info, reply);
}

static void parse_5xx(const facebook_parse_input *input, facebook_parse_work *work, facebook_parse_output *reply) {
    facebook_error_info info;
    reply->done_arg.flags = CHANNELS_DONE_FLAG_EXCHANGED;
    reply->result.exchanged = 1u;
    if (facebook_parse_error_body(work, input->body, &info)) copy_error_info(&info, reply);
    mark_check_unsure(input, reply);
    finish_result(input, OUTCALL_OUTCOME_UNKNOWN, input->retry_after_s, reply);
}

static bool answers_for_the_page(const facebook_parse_input *input, facebook_parse_output *reply) {
    core_str_t named = {reply->done_arg.remote_id, reply->done_arg.remote_id_bytes};
    bool is_check = input->operation == CHANNELS_OP_CHECK;
    if (facebook_is_post_of(named, input->page) && !(is_check && input->is_moved)) return true;
    memset(reply->done_arg.remote_id, 0, sizeof reply->done_arg.remote_id);
    reply->done_arg.remote_id_bytes = 0u;
    mark_check_unsure(input, reply);
    return is_check;
}

static void parse_2xx(const facebook_parse_input *input, facebook_parse_work *work, facebook_parse_output *reply) {
    bool parsed = false;
    reply->done_arg.flags = CHANNELS_DONE_FLAG_EXCHANGED;
    reply->result.exchanged = 1u;
    if (input->operation == CHANNELS_OP_SEND) {
        parsed = facebook_parse_send_ok(work, input->body, &reply->done_arg);
    } else if (input->operation == CHANNELS_OP_EDIT || input->operation == CHANNELS_OP_DELETE) {
        parsed = facebook_parse_bool_success(work, input->body);
    } else if (input->operation == CHANNELS_OP_CHECK) {
        parsed = facebook_parse_check_ok(work, input, &reply->done_arg);
    }
    if (!parsed) mark_check_unsure(input, reply);
    else parsed = answers_for_the_page(input, reply);
    finish_result(input, parsed ? OUTCALL_OUTCOME_OK : OUTCALL_OUTCOME_BAD_ANSWER, 0u, reply);
}

static void parse_http_status(const facebook_parse_input *input, facebook_parse_work *work,
                              facebook_parse_output *reply) {
    if (input->http_status >= HTTP_STATUS_FINAL_FIRST && input->http_status < HTTP_STATUS_MULTIPLE_CHOICES) { parse_2xx(input, work, reply); return; }
    if (input->http_status >= HTTP_STATUS_BAD_REQUEST && input->http_status < HTTP_STATUS_SERVER_ERROR_FIRST) { parse_4xx(input, work, reply); return; }
    if (input->http_status >= HTTP_STATUS_SERVER_ERROR_FIRST && input->http_status <= HTTP_STATUS_LAST) { parse_5xx(input, work, reply); return; }
    reply->done_arg.flags = CHANNELS_DONE_FLAG_EXCHANGED;
    reply->result.exchanged = 1u;
    mark_check_unsure(input, reply);
    finish_result(input, OUTCALL_OUTCOME_BAD_ANSWER, 0u, reply);
}

void facebook_parse_answer(const facebook_parse_input *input, facebook_parse_work *work, facebook_parse_output *reply) {
    if (input == NULL || work == NULL || reply == NULL) return;
    memset(work, 0, sizeof *work);
    memset(reply, 0, sizeof *reply);
    if (input->driver_outcome != FACEBOOK_DRIVER_ANSWERED) { parse_driver_failure(input, reply); return; }
    parse_http_status(input, work, reply);
}
