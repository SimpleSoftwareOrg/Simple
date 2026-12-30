#include <string.h>

#include "lib/fmt/httpdef/httpdef.h"
#include "systems/posting/channels/gbp/src/gbp_parse_part.h"

static uint32_t clamp_retry(uint32_t retry_after_s) { return retry_after_s <= OUTCALL_RETRY_AFTER_MAX ? retry_after_s : OUTCALL_RETRY_AFTER_MAX; }
static uint16_t clamp_status(uint16_t status) { return status <= CHANNELS_HTTP_STATUS_MAX ? status : 0; }

bool gbp_pack_remote_id(core_str_t full_name, channels_done_arg *done) {
    core_str_t chosen = full_name; if (!gbp_valid_post_name(full_name)) return false;
    if (chosen.len > CHANNELS_DONE_REMOTE_ID_MAX) chosen = gbp_short_post_id(full_name);
    if (chosen.len == 0 || chosen.len > CHANNELS_DONE_REMOTE_ID_MAX) return false; memcpy(done->remote_id, chosen.ptr, chosen.len);
    memcpy(&done->remote_id_bytes, &chosen.len, sizeof done->remote_id_bytes); return true;
}

void gbp_verdict_init_result(const gbp_parse_input *input, uint8_t outcome, uint8_t exchanged, gbp_parsed *parsed) {
    channels_done_arg done; memset(parsed, 0, sizeof *parsed);
    memset(&done, 0, sizeof done); done.flags = exchanged != 0 ? CHANNELS_DONE_FLAG_EXCHANGED : CHANNELS_DONE_FLAG_NOT_SENT;
    if (outcome == OUTCALL_OUTCOME_UNAUTHORIZED && input->answered.status == HTTP_STATUS_UNAUTHORIZED &&
        input->operation != CHANNELS_OP_TOKEN_REFRESH) done.flags |= CHANNELS_DONE_FLAG_REFRESH;
    parsed->result.go_seq = input->answered.go_seq; parsed->result.retry_after_s = clamp_retry(input->answered.retry_after_s);
    parsed->result.http_status = clamp_status(input->answered.status); parsed->result.outcome = outcome;
    parsed->result.exchanged = exchanged != 0 ? 1u : 0u; memcpy(parsed->result.done_arg, &done, sizeof done);
}

static uint8_t pre_send_outcome_of(uint8_t driver) {
    if (driver == GBP_DRIVER_UNREACHABLE || driver == GBP_DRIVER_TLS) return OUTCALL_OUTCOME_UNREACHABLE;
    if (driver == GBP_DRIVER_TOO_LARGE || driver == GBP_DRIVER_NO_ROOM) return OUTCALL_OUTCOME_TOO_LARGE; return OUTCALL_OUTCOME_UNKNOWN;
}

static uint8_t key_outcome_of(uint8_t driver) {
    if (driver == GBP_DRIVER_KEY_LOCKED) return OUTCALL_OUTCOME_KEY_LOCKED;
    if (driver == GBP_DRIVER_KEY_AWAY) return OUTCALL_OUTCOME_KEY_AWAY;
    return driver == GBP_DRIVER_NO_SECRET ? OUTCALL_OUTCOME_NOT_CONFIGURED : OUTCALL_OUTCOME_UNKNOWN;
}

static uint8_t driver_outcome_of(uint8_t driver, uint8_t sent) {
    const uint8_t key_outcome = key_outcome_of(driver);
    if (key_outcome != OUTCALL_OUTCOME_UNKNOWN) return key_outcome;
    if (driver == GBP_DRIVER_BUSY) return OUTCALL_OUTCOME_LIMITED;
    if (driver == GBP_DRIVER_BAD_ANSWER) return OUTCALL_OUTCOME_BAD_ANSWER; if (driver == GBP_DRIVER_TIMEOUT) return OUTCALL_OUTCOME_TIMEOUT;
    if (sent == 0) return pre_send_outcome_of(driver); return OUTCALL_OUTCOME_UNKNOWN;
}

void gbp_verdict_driver(const gbp_parse_input *input, gbp_parsed *parsed) {
    uint8_t driver = input->answered.outcome; uint8_t sent = input->answered.exchanged != 0 ? 1u : 0u;
    uint8_t outcome = driver_outcome_of(driver, sent);
    if (key_outcome_of(driver) != OUTCALL_OUTCOME_UNKNOWN || driver == GBP_DRIVER_BUSY) sent = 0;
    gbp_verdict_init_result(input, outcome, sent, parsed);
}

static bool valid_refresh_expiry(const outcall_answered *event) {
    uint64_t life = event->plain_number[GBP_PLAIN_EXPIRES_IN]; if (event->captured == 0 || event->plain_count <= GBP_PLAIN_EXPIRES_IN) return false;
    if (event->plain_state[GBP_PLAIN_EXPIRES_IN] != 1) return false; return life >= GBP_TOKEN_LIFE_MIN_S && life <= GBP_TOKEN_LIFE_MAX_S;
}

static void refresh_ok(const gbp_parse_input *input, gbp_parsed *parsed) {
    uint64_t life = input->answered.plain_number[GBP_PLAIN_EXPIRES_IN]; channels_done_arg done;
    gbp_verdict_init_result(input, OUTCALL_OUTCOME_OK, 1, parsed); memcpy(&done, parsed->result.done_arg, sizeof done);
    done.flags = CHANNELS_DONE_FLAG_EXCHANGED | CHANNELS_DONE_FLAG_CAPTURED; memcpy(&done.expires_in_s, &life, sizeof done.expires_in_s);
    memcpy(parsed->result.done_arg, &done, sizeof done);
}

void gbp_verdict_refresh(const gbp_parse_input *input, gbp_parsed *parsed) {
    uint16_t status = input->answered.status;
    if (status == HTTP_STATUS_OK && valid_refresh_expiry(&input->answered)) {
        refresh_ok(input, parsed); return;
    }
    if (status == HTTP_STATUS_BAD_REQUEST || status == HTTP_STATUS_UNAUTHORIZED || status == HTTP_STATUS_FORBIDDEN) {
        gbp_verdict_init_result(input, OUTCALL_OUTCOME_UNAUTHORIZED, 1, parsed); parsed->refresh_then_retry = status == HTTP_STATUS_UNAUTHORIZED ? 1u : 0u;
    } else if (status == HTTP_STATUS_TOO_MANY_REQUESTS) {
        gbp_verdict_init_result(input, OUTCALL_OUTCOME_LIMITED, 1, parsed);
    } else if (status >= HTTP_STATUS_SERVER_ERROR_FIRST && status <= HTTP_STATUS_LAST) {
        gbp_verdict_init_result(input, OUTCALL_OUTCOME_UNKNOWN, 1, parsed);
    } else {
        gbp_verdict_init_result(input, OUTCALL_OUTCOME_BAD_ANSWER, 1, parsed);
    }
}

static uint8_t classify_error_text(core_str_t status_text) {
    if (core_str_eq(status_text, core_str_from_cstr("UNAUTHENTICATED"))) return GBP_ERR_UNAUTHENTICATED;
    if (core_str_eq(status_text, core_str_from_cstr("PERMISSION_DENIED"))) return GBP_ERR_PERMISSION_DENIED;
    if (core_str_eq(status_text, core_str_from_cstr("INVALID_ARGUMENT"))) return GBP_ERR_INVALID_ARGUMENT;
    if (core_str_eq(status_text, core_str_from_cstr("FAILED_PRECONDITION"))) return GBP_ERR_FAILED_PRECONDITION;
    if (core_str_eq(status_text, core_str_from_cstr("NOT_FOUND"))) return GBP_ERR_NOT_FOUND;
    if (core_str_eq(status_text, core_str_from_cstr("RESOURCE_EXHAUSTED"))) return GBP_ERR_RESOURCE_EXHAUSTED; return GBP_ERR_OTHER;
}

static uint8_t classify_error_status(uint16_t http_status, core_str_t status_text) {
    uint8_t by_text = classify_error_text(status_text); if (by_text != GBP_ERR_OTHER) return by_text;
    if (http_status == HTTP_STATUS_UNAUTHORIZED) return GBP_ERR_UNAUTHENTICATED; if (http_status == HTTP_STATUS_FORBIDDEN) return GBP_ERR_PERMISSION_DENIED;
    if (http_status == HTTP_STATUS_NOT_FOUND) return GBP_ERR_NOT_FOUND; if (http_status == HTTP_STATUS_TOO_MANY_REQUESTS) return GBP_ERR_RESOURCE_EXHAUSTED;
    return GBP_ERR_OTHER;
}

static void copy_error_detail(const gbp_error_fields *error, gbp_parsed *parsed) {
    channels_done_arg done; memcpy(&done, parsed->result.done_arg, sizeof done);
    done.error_code = error->code; memcpy(parsed->result.done_arg, &done, sizeof done);
    if (error->message_bytes > 0) {
        memcpy(parsed->message, error->message, error->message_bytes); parsed->message_bytes = error->message_bytes;
    }
}

static bool changes_a_post(uint16_t operation) {
    return operation == CHANNELS_OP_EDIT || operation == CHANNELS_OP_DELETE;
}

void gbp_verdict_named(const gbp_parse_input *input, uint8_t verdict, gbp_parsed *parsed) {
    channels_done_arg done;
    gbp_verdict_init_result(input, OUTCALL_OUTCOME_OK, 1, parsed);
    memcpy(&done, parsed->result.done_arg, sizeof done);
    done.check_verdict = verdict;
    memcpy(parsed->result.done_arg, &done, sizeof done);
}

static void handle_404(const gbp_parse_input *input, gbp_parsed *parsed) {
    channels_done_arg done; gbp_verdict_init_result(input, OUTCALL_OUTCOME_REFUSED, 1, parsed);
    parsed->error_kind = GBP_ERR_NOT_FOUND;
    if (input->operation == CHANNELS_OP_CHECK && input->by_name != 0) {
        gbp_verdict_named(input, CHANNELS_CHECK_ABSENT, parsed);
        return;
    }
    if (changes_a_post(input->operation)) {
        parsed->gone_absent = 1; memcpy(&done, parsed->result.done_arg, sizeof done);
        done.check_verdict = CHANNELS_CHECK_ABSENT; memcpy(parsed->result.done_arg, &done, sizeof done);
    }
}

static void handle_400(const gbp_parse_input *input, bool parsed_err, uint8_t err_kind, gbp_parsed *parsed) {
    if (parsed_err && (err_kind == GBP_ERR_INVALID_ARGUMENT || err_kind == GBP_ERR_FAILED_PRECONDITION)) {
        gbp_verdict_init_result(input, OUTCALL_OUTCOME_REFUSED, 1, parsed); parsed->error_kind = err_kind;
    } else {
        gbp_verdict_init_result(input, OUTCALL_OUTCOME_BAD_ANSWER, 1, parsed);
    }
}

static void handle_key_or_right(const gbp_parse_input *input, gbp_parsed *parsed) {
    uint16_t status = input->answered.status;
    bool only_this_post = status == HTTP_STATUS_FORBIDDEN && changes_a_post(input->operation);
    gbp_verdict_init_result(input, only_this_post ? OUTCALL_OUTCOME_REFUSED : OUTCALL_OUTCOME_UNAUTHORIZED, 1, parsed);
    parsed->error_kind = status == HTTP_STATUS_UNAUTHORIZED ? GBP_ERR_UNAUTHENTICATED : GBP_ERR_PERMISSION_DENIED;
    parsed->refresh_then_retry = status == HTTP_STATUS_UNAUTHORIZED ? 1u : 0u;
}

static void classify_4xx_body(const gbp_parse_input *input, bool parsed_err, uint8_t err_kind, gbp_parsed *parsed) {
    uint16_t status = input->answered.status;
    if (status == HTTP_STATUS_TOO_MANY_REQUESTS) {
        gbp_verdict_init_result(input, OUTCALL_OUTCOME_LIMITED, 1, parsed); parsed->error_kind = GBP_ERR_RESOURCE_EXHAUSTED;
    } else if (status == HTTP_STATUS_UNAUTHORIZED || status == HTTP_STATUS_FORBIDDEN) {
        handle_key_or_right(input, parsed);
    } else if (status == HTTP_STATUS_NOT_FOUND) {
        handle_404(input, parsed);
    } else if (status == HTTP_STATUS_BAD_REQUEST) {
        handle_400(input, parsed_err, err_kind, parsed);
    } else {
        gbp_verdict_init_result(input, OUTCALL_OUTCOME_BAD_ANSWER, 1, parsed);
    }
}

static void handle_4xx(gbp_parse_work *work, const gbp_parse_input *input, gbp_parsed *parsed) {
    bool parsed_err = gbp_json_parse_error(work, input->body);
    core_str_t status_text = {work->error.status, work->error.status_bytes};
    uint8_t err_kind;
    if (work->error.bad_shape != 0) {
        gbp_verdict_init_result(input, OUTCALL_OUTCOME_BAD_ANSWER, 1, parsed);
        return;
    }
    err_kind = classify_error_status(input->answered.status, status_text);
    classify_4xx_body(input, parsed_err, err_kind, parsed);
    if (parsed_err) copy_error_detail(&work->error, parsed);
}

static void copy_post_detail(const gbp_post_fields *post, gbp_parsed *parsed) {
    parsed->post_state = post->post_state; parsed->check_later = post->post_state == GBP_POST_PROCESSING ? 1u : 0u;
    if (post->name_bytes > 0) {
        memcpy(parsed->remote_name, post->name, post->name_bytes); parsed->remote_name_bytes = post->name_bytes;
    }
    if (post->url_bytes > 0) {
        memcpy(parsed->search_url, post->search_url, post->url_bytes); parsed->search_url_bytes = post->url_bytes;
    }
}

static void finish_post_ok(const gbp_post_fields *post, const gbp_parse_input *input, gbp_parsed *parsed) {
    channels_done_arg done; core_str_t full_name = {post->name, post->name_bytes};
    uint8_t outcome = post->post_state == GBP_POST_REJECTED ? OUTCALL_OUTCOME_REFUSED : OUTCALL_OUTCOME_OK;
    gbp_verdict_init_result(input, outcome, 1, parsed); copy_post_detail(post, parsed);
    memcpy(&done, parsed->result.done_arg, sizeof done);
    if (!gbp_pack_remote_id(full_name, &done) && outcome == OUTCALL_OUTCOME_OK) {
        gbp_verdict_init_result(input, OUTCALL_OUTCOME_BAD_ANSWER, 1, parsed); copy_post_detail(post, parsed);
        return;
    }
    memcpy(parsed->result.done_arg, &done, sizeof done);
}

static void handle_post_ok(gbp_parse_work *work, const gbp_parse_input *input, gbp_parsed *parsed) {
    core_str_t full_name;
    if (!gbp_json_parse_post(work, input->body) || work->post.seen_name == 0 || work->post.seen_state == 0 ||
        work->post.post_state == GBP_POST_OTHER) {
        gbp_verdict_init_result(input, OUTCALL_OUTCOME_BAD_ANSWER, 1, parsed); return;
    }
    full_name = (core_str_t){work->post.name, work->post.name_bytes};
    if (!gbp_valid_post_name(full_name)) {
        gbp_verdict_init_result(input, OUTCALL_OUTCOME_BAD_ANSWER, 1, parsed); return;
    }
    finish_post_ok(&work->post, input, parsed);
}

static void say_rejected(gbp_parsed *parsed) {
    static const char words[] = "Google has rejected this post";
    memcpy(parsed->message, words, sizeof words - 1u);
    parsed->message_bytes = sizeof words - 1u;
}

static void handle_check_ok(gbp_parse_work *work, const gbp_parse_input *input, gbp_parsed *parsed) {
    channels_done_arg done; uint8_t verdict = gbp_check_list(work, input, &work->matched);
    if (verdict == CHANNELS_CHECK_NONE) {
        gbp_verdict_init_result(input, OUTCALL_OUTCOME_BAD_ANSWER, 1, parsed); return;
    }
    gbp_verdict_init_result(input, OUTCALL_OUTCOME_OK, 1, parsed); memcpy(&done, parsed->result.done_arg, sizeof done);
    done.check_verdict = verdict;
    if (verdict == CHANNELS_CHECK_PRESENT || verdict == CHANNELS_CHECK_REJECTED_AFTER) {
        core_str_t full_name = {work->matched.name, work->matched.name_bytes}; copy_post_detail(&work->matched, parsed);
        if (verdict == CHANNELS_CHECK_REJECTED_AFTER && input->is_live == 0) say_rejected(parsed);
        if (!gbp_pack_remote_id(full_name, &done)) done.check_verdict = CHANNELS_CHECK_UNSURE;
    }
    memcpy(parsed->result.done_arg, &done, sizeof done);
}

static void handle_named_ok(gbp_parse_work *work, const gbp_parse_input *input, gbp_parsed *parsed) {
    channels_done_arg done;
    core_str_t full_name;
    bool read = gbp_json_parse_post(work, input->body) && work->post.seen_state != 0;
    full_name = (core_str_t){work->post.name, work->post.name_bytes};
    memset(&done, 0, sizeof done);
    if (!read || !gbp_pack_remote_id(full_name, &done)) {
        gbp_verdict_init_result(input, OUTCALL_OUTCOME_BAD_ANSWER, 1, parsed);
        return;
    }
    gbp_verdict_named(input, gbp_state_verdict(&work->post, input), parsed);
    copy_post_detail(&work->post, parsed);
    done.flags = CHANNELS_DONE_FLAG_EXCHANGED;
    done.check_verdict = gbp_state_verdict(&work->post, input);
    memcpy(parsed->result.done_arg, &done, sizeof done);
}

static bool is_handled_4xx(uint16_t status) {
    return status == HTTP_STATUS_BAD_REQUEST || status == HTTP_STATUS_UNAUTHORIZED || status == HTTP_STATUS_FORBIDDEN ||
           status == HTTP_STATUS_NOT_FOUND || status == HTTP_STATUS_TOO_MANY_REQUESTS;
}

static void handle_delete_ok(gbp_parse_work *work, const gbp_parse_input *input, gbp_parsed *parsed) {
    uint8_t outcome = gbp_json_parse_empty_object(work, input->body) ? OUTCALL_OUTCOME_OK : OUTCALL_OUTCOME_BAD_ANSWER;
    gbp_verdict_init_result(input, outcome, 1, parsed);
}

static bool is_post_success(uint16_t operation, uint16_t status) {
    if (operation == CHANNELS_OP_SEND) return status == HTTP_STATUS_OK || status == HTTP_STATUS_CREATED;
    return operation == CHANNELS_OP_EDIT && status == HTTP_STATUS_OK;
}

static void handle_2xx(gbp_parse_work *work, const gbp_parse_input *input, gbp_parsed *parsed) {
    uint16_t status = input->answered.status;
    if (is_post_success(input->operation, status)) {
        handle_post_ok(work, input, parsed);
    } else if (input->operation == CHANNELS_OP_DELETE && status == HTTP_STATUS_OK) {
        handle_delete_ok(work, input, parsed);
    } else if (input->operation == CHANNELS_OP_CHECK && status == HTTP_STATUS_OK) {
        if (input->by_name != 0) handle_named_ok(work, input, parsed);
        else handle_check_ok(work, input, parsed);
    } else {
        gbp_verdict_init_result(input, OUTCALL_OUTCOME_BAD_ANSWER, 1, parsed);
    }
}

void gbp_verdict_http(gbp_parse_work *work, const gbp_parse_input *input, gbp_parsed *parsed) {
    uint16_t status = input->answered.status;
    if (status >= HTTP_STATUS_SERVER_ERROR_FIRST && status <= HTTP_STATUS_LAST) {
        gbp_verdict_init_result(input, OUTCALL_OUTCOME_UNKNOWN, 1, parsed); parsed->error_kind = GBP_ERR_SERVER_ERROR;
    } else if (is_handled_4xx(status)) {
        handle_4xx(work, input, parsed);
    } else {
        handle_2xx(work, input, parsed);
    }
}
