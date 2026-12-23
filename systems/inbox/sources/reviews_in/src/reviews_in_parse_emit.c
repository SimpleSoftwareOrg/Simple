#include <string.h>

#include "systems/inbox/sources/reviews_in/src/reviews_in_internal.h"

typedef struct reviews_in_end_spec {
    uint32_t retry_s;
    uint8_t stop_reason;
    uint8_t outcome;
    uint8_t reserved[2];
} reviews_in_end_spec;

static uint8_t driver_to_outcome(uint8_t driver_outcome) {
    if (driver_outcome == REVIEWS_IN_DRIVER_UNREACHABLE || driver_outcome == REVIEWS_IN_DRIVER_TLS) {
        return OUTCALL_OUTCOME_UNREACHABLE;
    }
    if (driver_outcome == REVIEWS_IN_DRIVER_TIMEOUT) return OUTCALL_OUTCOME_TIMEOUT;
    if (driver_outcome == REVIEWS_IN_DRIVER_TOO_LARGE || driver_outcome == REVIEWS_IN_DRIVER_NO_ROOM) {
        return OUTCALL_OUTCOME_TOO_LARGE;
    }
    if (driver_outcome == REVIEWS_IN_DRIVER_BAD_ANSWER) return OUTCALL_OUTCOME_BAD_ANSWER;
    if (driver_outcome == REVIEWS_IN_DRIVER_NO_SECRET) return OUTCALL_OUTCOME_NOT_CONFIGURED;
    if (driver_outcome == REVIEWS_IN_DRIVER_BUSY) return OUTCALL_OUTCOME_LIMITED;
    return OUTCALL_OUTCOME_UNKNOWN;
}

uint16_t reviews_in_effective_status(const reviews_in_parse_work *work) {
    uint16_t narrowed = 0;
    if (work->status != 0 && work->status != REVIEWS_IN_HTTP_OK) return work->status;
    if (work->answer.sum.has_error != 0 && work->answer.sum.error_code > 0 && work->answer.sum.error_code <= OUTCALL_STATUS_MAX) {
        memcpy(&narrowed, &work->answer.sum.error_code, sizeof narrowed);
        return narrowed;
    }
    return work->status;
}

typedef struct reviews_in_result_spec {
    uint32_t retry_s;
    uint32_t commands;
    const reviews_in_done_arg *done_arg;
    uint8_t outcome;
    uint8_t reserved[7];
} reviews_in_result_spec;

static void emit_result_ext(const reviews_in_parse_work *work, const reviews_in_result_spec *spec, ev_out *out) {
    outcall_result result = {.go_seq = work->go_seq, .retry_after_s = spec->retry_s,
                             .commands = spec->commands,
                             .http_status = reviews_in_effective_status(work), .outcome = spec->outcome,
                             .exchanged = work->exchanged};
    if (spec->done_arg != NULL) memcpy(result.done_arg, spec->done_arg, sizeof *spec->done_arg);
    (void)reviews_in_emit_result(out, &result);
}

static void emit_result_only(const reviews_in_parse_work *work, uint8_t outcome, uint32_t retry_s, ev_out *out) {
    reviews_in_result_spec spec = {.retry_s = retry_s, .commands = 1U, .outcome = outcome};
    emit_result_ext(work, &spec, out);
}

static void emit_stop_and_end(const reviews_in_poll *poll, const reviews_in_parse_work *work,
                              const reviews_in_end_spec *spec, ev_out *out) {
    uint8_t already = SOURCES_STOP_NONE;
    uint16_t status = reviews_in_effective_status(work);
    sources_poll_ended ended = {.next_offset = poll->mark_utc, .call = work->call, .retry_after_s = spec->retry_s,
                                .http_status = status, .outcome = spec->outcome};
    reviews_in_done_arg done_arg = {.mark_utc = poll->mark_utc, .mark_nanos = poll->mark_nanos,
                                    .stopped_reason = spec->stop_reason};
    reviews_in_result_spec res_spec = {.retry_s = spec->retry_s, .commands = 0U,
                                       .done_arg = &done_arg, .outcome = spec->outcome};
    if (spec->stop_reason != SOURCES_STOP_NONE && !reviews_in_stopped(poll, &already)) {
        sources_reviews_stopped stopped = {.call = work->call, .http_status = status,
                                           .reason = spec->stop_reason, .channel = SOURCES_CHANNEL_REVIEWS};
        (void)reviews_in_emit_stopped(out, &stopped);
    }
    (void)reviews_in_emit_poll_ended(out, &ended);
    emit_result_ext(work, &res_spec, out);
}

static void emit_end_no_stop(const reviews_in_poll *poll, const reviews_in_parse_work *work,
                             const reviews_in_end_spec *spec, ev_out *out) {
    sources_poll_ended ended = {.next_offset = poll->mark_utc, .call = work->call, .retry_after_s = spec->retry_s,
                                .http_status = reviews_in_effective_status(work), .outcome = spec->outcome};
    reviews_in_done_arg done_arg = {.mark_utc = poll->mark_utc, .mark_nanos = poll->mark_nanos};
    reviews_in_result_spec res_spec = {.retry_s = spec->retry_s, .commands = 0U,
                                       .done_arg = &done_arg, .outcome = spec->outcome};
    (void)reviews_in_emit_poll_ended(out, &ended);
    emit_result_ext(work, &res_spec, out);
}

static void emit_want_op(uint32_t call, uint16_t operation, uint8_t page_index, ev_out *out) {
    reviews_in_arg arg = {.page_index = page_index};
    outcall_want want = {.call = call, .service = SOURCES_SERVICE_REVIEWS, .operation = operation,
                         .budget_ms = REVIEWS_IN_REQUEST_BUDGET_MS, .attempts_max = 1};
    memcpy(want.arg, &arg, sizeof arg);
    (void)reviews_in_emit_want(out, &want);
}

static void ask_for_token(const reviews_in_parse_work *work, uint8_t outcome, ev_out *out) {
    emit_want_op(work->call, SOURCES_OP_REFRESH_TOKEN, 0, out);
    emit_result_only(work, outcome, 0, out);
}

void reviews_in_finish_driver_error(const reviews_in_poll *poll, const reviews_in_parse_work *work, ev_out *out) {
    reviews_in_end_spec spec = {.outcome = driver_to_outcome(work->outcome)};
    if (work->outcome == REVIEWS_IN_DRIVER_NO_SECRET && work->refreshed == 0) {
        ask_for_token(work, spec.outcome, out);
        return;
    }
    emit_end_no_stop(poll, work, &spec, out);
}

void reviews_in_finish_refresh(const reviews_in_poll *poll, const reviews_in_parse_work *work, ev_out *out) {
    reviews_in_end_spec spec = {.stop_reason = SOURCES_STOP_UNAUTHORIZED, .outcome = OUTCALL_OUTCOME_UNAUTHORIZED};
    if (work->outcome != REVIEWS_IN_DRIVER_ANSWERED) {
        reviews_in_finish_driver_error(poll, work, out);
        return;
    }
    if (work->status == REVIEWS_IN_HTTP_OK && work->captured > 0) {
        emit_want_op(work->call, SOURCES_OP_LIST_REVIEWS, poll->page_index >= 1 ? poll->page_index : 1U, out);
        emit_result_only(work, OUTCALL_OUTCOME_OK, 0, out);
        return;
    }
    if (work->status == REVIEWS_IN_HTTP_LIMITED) {
        spec = (reviews_in_end_spec){.retry_s = reviews_in_clamp_retry(work->event_retry_s, 0),
                                     .outcome = OUTCALL_OUTCOME_LIMITED};
    } else if (work->status >= REVIEWS_IN_HTTP_SERVER_MIN && work->status <= REVIEWS_IN_HTTP_SERVER_MAX) {
        spec = (reviews_in_end_spec){.outcome = OUTCALL_OUTCOME_UNKNOWN};
    }
    if (spec.stop_reason != SOURCES_STOP_NONE) emit_stop_and_end(poll, work, &spec, out);
    else emit_end_no_stop(poll, work, &spec, out);
}

static void emit_staged_items(const reviews_in_parse_work *work, ev_out *out) {
    for (uint16_t index = 0; index < work->answer.sum.accepted; index++) {
        if (!reviews_in_emit_message_ready(out, &work->ready[index])) return;
        if (!reviews_in_emit_text_span(out, &work->span[index])) return;
        if (!reviews_in_emit_review_seen(out, &work->seen[index])) return;
        if (work->has_recipient[index] != 0U &&
            !reviews_in_emit_recipient_blob_long(out, &work->recipient[index])) return;
    }
    if (work->answer.sum.has_rating != 0 || work->answer.sum.has_total != 0) {
        sources_reviews_summary sum = {.call = work->call, .total_count = work->answer.sum.total_count,
                                       .average_milli = work->answer.sum.average_milli,
                                       .has_rating = work->answer.sum.has_rating, .has_total = work->answer.sum.has_total,
                                       .channel = SOURCES_CHANNEL_REVIEWS};
        (void)reviews_in_emit_summary(out, &sum);
    }
}

static bool pick_newest(const reviews_in_poll *poll, const reviews_in_parse_work *work,
                        reviews_answer_stamp *out_newest) {
    reviews_answer_stamp pending = {.utc = poll->pending_newest_utc, .nanos = poll->pending_newest_nanos};
    if (poll->has_pending_newest != 0 && work->answer.sum.has_newest != 0) {
        *out_newest = reviews_answer_stamp_cmp(&pending, &work->answer.sum.newest) >= 0 ? pending : work->answer.sum.newest;
        return true;
    }
    if (poll->has_pending_newest != 0) {
        *out_newest = pending;
        return true;
    }
    if (work->answer.sum.has_newest != 0) {
        *out_newest = work->answer.sum.newest;
        return true;
    }
    return false;
}

static int64_t next_mark_value(const reviews_in_poll *poll, const reviews_in_parse_work *work,
                               const reviews_answer_stamp *newest) {
    reviews_answer_stamp cur_mark = {.utc = poll->mark_utc, .nanos = poll->mark_nanos};
    if (newest != NULL && (poll->has_mark == 0 || reviews_answer_stamp_cmp(newest, &cur_mark) > 0)) {
        return newest->utc;
    }
    if (work->has_base_mark == 0) return work->now_utc;
    return -1;
}

static void emit_completed_mark(const reviews_in_parse_work *work, int64_t mark_utc,
                                uint32_t mark_nanos, ev_out *out) {
    sources_reviews_mark mark = {.mark_utc = mark_utc, .mark_nanos = mark_nanos,
                                 .call = work->call, .channel = SOURCES_CHANNEL_REVIEWS};
    (void)reviews_in_emit_mark(out, &mark);
}

static void finish_complete_poll(const reviews_in_poll *poll, const reviews_in_parse_work *work,
                                 const reviews_answer_stamp *newest, ev_out *out) {
    int64_t mark_utc = next_mark_value(poll, work, newest);
    int64_t next_mark_utc = mark_utc >= 0 ? mark_utc : poll->mark_utc;
    uint32_t next_nanos = mark_utc >= 0
                              ? (newest != NULL && mark_utc == newest->utc ? newest->nanos : 0U)
                              : poll->mark_nanos;
    if (mark_utc >= 0) emit_completed_mark(work, mark_utc, next_nanos, out);
    sources_poll_ended ended = {.next_offset = next_mark_utc, .call = work->call,
                                .updates = reviews_answer_sat_add(poll->poll_reviews, work->answer.sum.reviews),
                                .accepted = reviews_answer_sat_add(poll->poll_accepted, work->answer.sum.accepted),
                                .dropped = reviews_answer_sat_add(poll->poll_dropped, work->answer.sum.dropped),
                                .no_text = reviews_answer_sat_add(poll->poll_no_text, work->answer.sum.no_text),
                                .http_status = REVIEWS_IN_HTTP_OK, .outcome = OUTCALL_OUTCOME_OK};
    reviews_in_done_arg done_arg = {.mark_utc = next_mark_utc, .mark_nanos = next_nanos,
                                    .reviews = ended.updates, .accepted = ended.accepted,
                                    .dropped = ended.dropped, .no_text = ended.no_text};
    reviews_in_result_spec res_spec = {.commands = 0U, .done_arg = &done_arg, .outcome = OUTCALL_OUTCOME_OK};
    (void)reviews_in_emit_poll_ended(out, &ended);
    emit_result_ext(work, &res_spec, out);
}

static void emit_next_page(const reviews_in_poll *poll, const reviews_in_parse_work *work,
                           const reviews_answer_stamp *newest, ev_out *out) {
    uint32_t next_val = (uint32_t)work->page_index + 1U;
    uint8_t next_page = 0;
    unsigned char *tail;
    if (next_val > SOURCES_REVIEWS_PAGES_MAX) return;
    memcpy(&next_page, &next_val, sizeof next_page);
    sources_reviews_page page = {
        .newest_utc = newest != NULL ? newest->utc : 0, .call = work->call,
        .newest_nanos = newest != NULL ? newest->nanos : 0, .token_bytes = work->answer.sum.token_bytes,
        .reviews_so_far = reviews_answer_sat_add(poll->poll_reviews, work->answer.sum.reviews),
        .accepted_so_far = reviews_answer_sat_add(poll->poll_accepted, work->answer.sum.accepted),
        .dropped_so_far = reviews_answer_sat_add(poll->poll_dropped, work->answer.sum.dropped),
        .no_text_so_far = reviews_answer_sat_add(poll->poll_no_text, work->answer.sum.no_text),
        .page_index = next_page, .has_newest = newest != NULL ? 1U : 0U, .channel = SOURCES_CHANNEL_REVIEWS};
    tail = reviews_in_emit_page(out, &page, work->answer.sum.token_bytes);
    if (tail != NULL && work->answer.sum.token_bytes > 0) memcpy(tail, work->answer.token_enc, work->answer.sum.token_bytes);
    if (tail != NULL) ev_commit(out);
    emit_want_op(work->call, SOURCES_OP_LIST_REVIEWS, next_page, out);
    emit_result_only(work, OUTCALL_OUTCOME_OK, 0, out);
}

static void handle_list_unauthorized(const reviews_in_poll *poll, const reviews_in_parse_work *work, ev_out *out) {
    reviews_in_end_spec spec = {.stop_reason = SOURCES_STOP_UNAUTHORIZED, .outcome = OUTCALL_OUTCOME_UNAUTHORIZED};
    if (work->refreshed == 0) {
        ask_for_token(work, OUTCALL_OUTCOME_UNAUTHORIZED, out);
        return;
    }
    emit_stop_and_end(poll, work, &spec, out);
}

static void handle_list_error(const reviews_in_poll *poll, const reviews_in_parse_work *work,
                              uint16_t status, ev_out *out) {
    reviews_in_end_spec spec = {.outcome = OUTCALL_OUTCOME_BAD_ANSWER};
    if (status == REVIEWS_IN_HTTP_UNAUTHORIZED) {
        handle_list_unauthorized(poll, work, out);
        return;
    }
    if (status == REVIEWS_IN_HTTP_FORBIDDEN) {
        spec = (reviews_in_end_spec){.stop_reason = SOURCES_REVIEWS_STOP_PERMISSION, .outcome = OUTCALL_OUTCOME_REFUSED};
    } else if (status == REVIEWS_IN_HTTP_NOT_FOUND) {
        spec = (reviews_in_end_spec){.stop_reason = SOURCES_REVIEWS_STOP_NOT_FOUND, .outcome = OUTCALL_OUTCOME_REFUSED};
    } else if (status == REVIEWS_IN_HTTP_LIMITED) {
        spec = (reviews_in_end_spec){.retry_s = reviews_in_clamp_retry(work->event_retry_s, 0),
                                     .outcome = OUTCALL_OUTCOME_LIMITED};
    } else if (status >= REVIEWS_IN_HTTP_SERVER_MIN && status <= REVIEWS_IN_HTTP_SERVER_MAX) {
        spec.outcome = OUTCALL_OUTCOME_UNKNOWN;
    }
    if (spec.stop_reason != SOURCES_STOP_NONE) emit_stop_and_end(poll, work, &spec, out);
    else emit_end_no_stop(poll, work, &spec, out);
}

void reviews_in_finish_list(const reviews_in_poll *poll, const reviews_in_parse_work *work, ev_out *out) {
    uint16_t status = reviews_in_effective_status(work);
    reviews_answer_stamp newest = {0, 0, 0};
    const reviews_answer_stamp *chosen;
    bool can_page;
    if (status != REVIEWS_IN_HTTP_OK || work->answer.sum.has_error != 0) {
        handle_list_error(poll, work, status, out);
        return;
    }
    chosen = pick_newest(poll, work, &newest) ? &newest : NULL;
    can_page = work->answer.sum.hit_cutoff == 0 && work->answer.sum.has_next_token != 0 &&
               work->page_index < SOURCES_REVIEWS_PAGES_MAX;
    emit_staged_items(work, out);
    if (can_page) emit_next_page(poll, work, chosen, out);
    else finish_complete_poll(poll, work, chosen, out);
}
