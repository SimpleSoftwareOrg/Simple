#include <string.h>

#include "lib/fmt/httpdef/httpdef.h"
#include "systems/posting/shared/posting_media/posting_media.h"

enum { DONE_RETRY_WAIT_MAX_S = 900 };

static bool flag_not_sent(uint8_t flags) {
    bool not_sent = (flags & POSTING_MEDIA_DONE_FLAG_NOT_SENT) != 0;
    bool exchanged = (flags & POSTING_MEDIA_DONE_FLAG_EXCHANGED) != 0;
    return not_sent && !exchanged;
}

static void copy_remote(const posting_media_done_input *input, posting_media_done_output *output) {
    uint8_t count = input->remote_id_bytes;
    if (count > POSTING_MEDIA_REMOTE_ID_MAX) count = POSTING_MEDIA_REMOTE_ID_MAX;
    output->remote_bytes = count;
    if (count > 0) memcpy(output->remote_id, input->remote_id, count);
}

static void copy_media_count(const posting_media_done_input *input, posting_media_done_output *output) {
    uint32_t count;
    if (input->expires_in_s < 1 || input->expires_in_s > POSTING_MEDIA_CAROUSEL_MAX) return;
    count = input->expires_in_s;
    memcpy(&output->media_count, &count, sizeof output->media_count);
}

static void classify_ok_publish(const posting_media_done_input *input, posting_media_done_output *output) {
    if (input->two_step != 0 && input->step == POSTING_MEDIA_STEP_CONTAINER) {
        if (input->remote_id_bytes == 0 || input->remote_id_bytes > POSTING_MEDIA_CALL_REF_MAX) {
            output->result = POSTING_MEDIA_RESULT_UNKNOWN;
            output->reason = POSTING_MEDIA_UNKNOWN_BAD_ANSWER;
            return;
        }
        output->result = POSTING_MEDIA_RESULT_CONTAINER_READY;
        copy_media_count(input, output);
        copy_remote(input, output);
        return;
    }
    output->result = POSTING_MEDIA_RESULT_LIVE;
    copy_remote(input, output);
}

static void classify_ok(const posting_media_done_input *input, posting_media_done_output *output) {
    if (input->operation == POSTING_MEDIA_OP_TOKEN_REFRESH) {
        output->result = (input->flags & POSTING_MEDIA_DONE_FLAG_CAPTURED) != 0 ? POSTING_MEDIA_RESULT_REFRESHED
                                                                         : POSTING_MEDIA_RESULT_AUTH_REFUSED;
        return;
    }
    if (input->operation == POSTING_MEDIA_OP_CHECK) {
        uint8_t verdict = input->check_verdict;
        output->verdict = (verdict >= POSTING_MEDIA_CHECK_PRESENT && verdict <= POSTING_MEDIA_CHECK_MAX)
                              ? verdict : POSTING_MEDIA_CHECK_UNSURE;
        output->result = POSTING_MEDIA_RESULT_LIVE;
        copy_media_count(input, output);
        copy_remote(input, output);
        return;
    }
    classify_ok_publish(input, output);
}

static void classify_limited(const posting_media_done_input *input, posting_media_done_output *output) {
    uint32_t wait_s;
    if (input->attempts == 0) {
        output->result = POSTING_MEDIA_RESULT_QUEUE_BUSY;
        output->retryable = 1;
        output->wait_s = POSTING_MEDIA_BUSY_WAIT_S;
        return;
    }
    wait_s = input->retry_after_s < POSTING_MEDIA_LIMITED_WAIT_MIN_S ? POSTING_MEDIA_LIMITED_WAIT_MIN_S : input->retry_after_s;
    output->result = POSTING_MEDIA_RESULT_RATE_LIMITED;
    output->wait_s = posting_media_clamp_wait(wait_s);
}

static void classify_transport(const posting_media_done_input *input, posting_media_done_output *output) {
    bool is_5xx = input->http_status >= HTTP_STATUS_SERVER_ERROR_FIRST && input->http_status <= HTTP_STATUS_LAST;
    if (flag_not_sent(input->flags) && !is_5xx) {
        output->result = POSTING_MEDIA_RESULT_RETRY;
        output->retryable = 1;
        output->wait_s = posting_media_backoff_s(POSTING_MEDIA_RETRY_WAIT_S, DONE_RETRY_WAIT_MAX_S, input->retry_count);
        return;
    }
    output->result = POSTING_MEDIA_RESULT_UNKNOWN;
    output->reason = input->outcome == POSTING_MEDIA_OUTCOME_LOST ? POSTING_MEDIA_UNKNOWN_LOST : POSTING_MEDIA_UNKNOWN_TIMEOUT;
    output->wait_s = posting_media_clamp_wait(input->retry_after_s);
}

static void classify_unknown(const posting_media_done_input *input, posting_media_done_output *output) {
    output->result = POSTING_MEDIA_RESULT_UNKNOWN;
    if (input->outcome == POSTING_MEDIA_OUTCOME_LOST) output->reason = POSTING_MEDIA_UNKNOWN_LOST;
    else if (input->outcome == POSTING_MEDIA_OUTCOME_BAD_ANSWER) output->reason = POSTING_MEDIA_UNKNOWN_BAD_ANSWER;
    else output->reason = POSTING_MEDIA_UNKNOWN_RESTART;
    if (input->remote_id_bytes > 0 && input->remote_id_bytes <= POSTING_MEDIA_CALL_REF_MAX) {
        output->remote_bytes = input->remote_id_bytes;
        memcpy(output->remote_id, input->remote_id, input->remote_id_bytes);
    }
}

static bool lacked_its_key(const posting_media_done_input *input) {
    return input->outcome == POSTING_MEDIA_OUTCOME_KEY_LOCKED || input->outcome == POSTING_MEDIA_OUTCOME_KEY_AWAY;
}

static void classify_key_wait(posting_media_done_output *output) {
    output->result = POSTING_MEDIA_RESULT_QUEUE_BUSY;
    output->retryable = 1;
    output->wait_s = POSTING_MEDIA_BUSY_WAIT_S;
}

static bool was_already_deleted(const posting_media_done_input *input) {
    return input->operation == POSTING_MEDIA_OP_DELETE && input->http_status == HTTP_STATUS_NOT_FOUND &&
           input->outcome != POSTING_MEDIA_OUTCOME_UNAUTHORIZED && input->outcome != POSTING_MEDIA_OUTCOME_BAD_ANSWER;
}

static void classify_non_ok(const posting_media_done_input *input, posting_media_done_output *output) {
    if (lacked_its_key(input)) {
        classify_key_wait(output);
    } else if (was_already_deleted(input)) {
        output->result = POSTING_MEDIA_RESULT_LIVE;
    } else if (input->outcome == POSTING_MEDIA_OUTCOME_LIMITED) {
        classify_limited(input, output);
    } else if (input->outcome == POSTING_MEDIA_OUTCOME_REFUSED || input->outcome == POSTING_MEDIA_OUTCOME_TOO_LARGE) {
        output->result = POSTING_MEDIA_RESULT_CONTENT_REFUSED;
    } else if (input->outcome == POSTING_MEDIA_OUTCOME_UNAUTHORIZED ||
               input->outcome == POSTING_MEDIA_OUTCOME_NOT_CONFIGURED) {
        output->result = POSTING_MEDIA_RESULT_AUTH_REFUSED;
    } else if (input->outcome == POSTING_MEDIA_OUTCOME_UNREACHABLE || input->outcome == POSTING_MEDIA_OUTCOME_TIMEOUT) {
        classify_transport(input, output);
    } else {
        classify_unknown(input, output);
    }
}

void posting_media_done_classify(const posting_media_done_input *input, posting_media_done_output *output) {
    if (input == NULL || output == NULL) return;
    memset(output, 0, sizeof *output);
    output->http_status = input->http_status <= POSTING_MEDIA_HTTP_STATUS_MAX ? input->http_status : 0;
    if (input->outcome == POSTING_MEDIA_OUTCOME_OK) {
        classify_ok(input, output);
        return;
    }
    classify_non_ok(input, output);
}
