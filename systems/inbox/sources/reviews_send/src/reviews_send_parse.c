#include <string.h>

#include "lib/fmt/httpdef/httpdef.h"
#include "systems/inbox/sources/reviews_send/src/reviews_send_internal.h"

static core_str_t reviews_send_body_of(const ev_view *view, const outcall_answered_blobs *event) {
    uint32_t blob_bytes = 0U;
    uint32_t tail_bytes = 0U;
    uint32_t plain_sum = (uint32_t)event->plain_bytes_1 + event->plain_bytes_2 +
                         event->plain_bytes_3 + event->plain_bytes_4;
    const unsigned char *ptr;
    if (event->in_blob != 0U) {
        ptr = ev_view_blob(view, event->blob_hash, &blob_bytes);
        if (ptr == NULL) return (core_str_t){NULL, 0};
        return (core_str_t){(const char *)ptr, blob_bytes};
    }
    if (event->body_bytes == 0U) return (core_str_t){"", 0};
    ptr = ev_view_tail(view, &tail_bytes);
    if (ptr == NULL || plain_sum > tail_bytes || tail_bytes - plain_sum < event->body_bytes) {
        return (core_str_t){NULL, 0};
    }
    return (core_str_t){(const char *)(ptr + plain_sum), event->body_bytes};
}

static void reviews_send_emit_parsed(ev_out *out, const outcall_answered_blobs *event,
                                     const reviews_send_parsed *parsed) {
    outcall_result result;
    memset(&result, 0, sizeof result);
    result.go_seq = event->go_seq;
    result.retry_after_s = parsed->retry_s;
    result.http_status = event->status <= OUTCALL_STATUS_MAX ? event->status : 0U;
    result.outcome = parsed->outcome;
    result.exchanged = event->exchanged != 0U ? 1U : 0U;
    if (parsed->outcome == OUTCALL_OUTCOME_NOT_CONFIGURED || event->outcome == REVIEWS_SEND_DRIVER_BAD_BLOB ||
        event->outcome == REVIEWS_SEND_DRIVER_BUSY) {
        result.exchanged = 0U;
    }
    memcpy(result.done_arg, &parsed->done_arg, sizeof parsed->done_arg);
    reviews_send_emit_result(out, &result);
}

static uint8_t reviews_send_driver_other(uint8_t drv, reviews_send_done_arg *done_arg) {
    if (drv == REVIEWS_SEND_DRIVER_NO_SECRET) {
        done_arg->fail_reason = SOURCES_SEND_FAIL_BAD_CONFIG;
        return OUTCALL_OUTCOME_NOT_CONFIGURED;
    }
    if (drv == REVIEWS_SEND_DRIVER_BAD_BLOB || drv == REVIEWS_SEND_DRIVER_BUSY) {
        done_arg->fail_reason = SOURCES_SEND_FAIL_NOT_SENT;
        return OUTCALL_OUTCOME_REFUSED;
    }
    if (drv == REVIEWS_SEND_DRIVER_AGAIN) {
        done_arg->unk_reason = SOURCES_SEND_UNK_RESTART;
        return OUTCALL_OUTCOME_UNKNOWN;
    }
    done_arg->unk_reason = SOURCES_SEND_UNK_BAD_ANSWER;
    return drv == REVIEWS_SEND_DRIVER_TOO_LARGE || drv == REVIEWS_SEND_DRIVER_NO_ROOM
               ? OUTCALL_OUTCOME_TOO_LARGE : OUTCALL_OUTCOME_BAD_ANSWER;
}

static uint8_t reviews_send_driver_map(const outcall_answered_blobs *event, reviews_send_done_arg *done_arg) {
    uint8_t drv = event->outcome;
    if (drv == REVIEWS_SEND_DRIVER_UNREACHABLE || drv == REVIEWS_SEND_DRIVER_TLS) {
        if (event->exchanged == 0U) done_arg->fail_reason = SOURCES_SEND_FAIL_UNREACHABLE;
        else done_arg->unk_reason = SOURCES_SEND_UNK_BAD_ANSWER;
        return OUTCALL_OUTCOME_UNREACHABLE;
    }
    if (drv == REVIEWS_SEND_DRIVER_TIMEOUT) {
        if (event->exchanged == 0U) done_arg->fail_reason = SOURCES_SEND_FAIL_NOT_SENT;
        else done_arg->unk_reason = SOURCES_SEND_UNK_TIMEOUT;
        return OUTCALL_OUTCOME_TIMEOUT;
    }
    return reviews_send_driver_other(drv, done_arg);
}

static uint8_t reviews_send_http_failure(uint32_t code, reviews_send_done_arg *done_arg) {
    done_arg->fail_reason = SOURCES_SEND_FAIL_REFUSED;
    return code == REVIEWS_SEND_HTTP_TOO_LARGE ? OUTCALL_OUTCOME_TOO_LARGE : OUTCALL_OUTCOME_REFUSED;
}

static uint8_t reviews_send_http_class(uint32_t code, reviews_send_done_arg *done_arg) {
    if (code == REVIEWS_SEND_HTTP_TOO_MANY) {
        done_arg->fail_reason = SOURCES_SEND_FAIL_REFUSED;
        return OUTCALL_OUTCOME_LIMITED;
    }
    if (code == REVIEWS_SEND_HTTP_UNAUTHORIZED || code == REVIEWS_SEND_HTTP_FORBIDDEN) {
        done_arg->fail_reason = SOURCES_SEND_FAIL_BAD_CONFIG;
        return OUTCALL_OUTCOME_UNAUTHORIZED;
    }
    if (code >= HTTP_STATUS_SERVER_ERROR_FIRST && code <= HTTP_STATUS_LAST) {
        done_arg->unk_reason = SOURCES_SEND_UNK_BAD_ANSWER;
        return OUTCALL_OUTCOME_UNKNOWN;
    }
    if (code == REVIEWS_SEND_HTTP_OK) {
        done_arg->unk_reason = SOURCES_SEND_UNK_BAD_ANSWER;
        return OUTCALL_OUTCOME_BAD_ANSWER;
    }
    return reviews_send_http_failure(code, done_arg);
}

static bool reviews_send_confirmed_ok(const outcall_answered_blobs *event,
                                      const reviews_send_json_doc *doc, bool parsed_ok) {
    if (!parsed_ok || event->status != REVIEWS_SEND_HTTP_OK) return false;
    return doc->comment_state == 1U && doc->has_error == 0U;
}

static uint32_t reviews_send_code_of(const outcall_answered_blobs *event, const reviews_send_json_doc *doc,
                                     bool parsed_ok) {
    if (event->status >= HTTP_STATUS_SERVER_ERROR_FIRST || !parsed_ok) return event->status;
    return doc->has_error != 0U && doc->has_error_code != 0U ? doc->error_code : event->status;
}

static void reviews_send_judge_body(const outcall_answered_blobs *event, const reviews_send_parse_work *work,
                                    bool parsed_ok, reviews_send_parsed *parsed) {
    const reviews_send_json_doc *doc = &work->doc;
    if (reviews_send_confirmed_ok(event, doc, parsed_ok) &&
        !reviews_send_all_zero(work->far_hash, SOURCES_HASH_BYTES)) {
        memcpy(parsed->done_arg.far_id_hash, work->far_hash, SOURCES_HASH_BYTES);
        parsed->done_arg.has_far_id = 1U;
        parsed->outcome = OUTCALL_OUTCOME_OK;
        return;
    }
    parsed->outcome = reviews_send_http_class(reviews_send_code_of(event, doc, parsed_ok), &parsed->done_arg);
    if (parsed->outcome == OUTCALL_OUTCOME_LIMITED) {
        parsed->retry_s = reviews_send_clamp_retry(event->retry_after_s, 0U);
    }
}

static bool reviews_send_needs_token(const outcall_answered_blobs *event) {
    if (event->outcome == REVIEWS_SEND_DRIVER_NO_SECRET) return true;
    return event->outcome == REVIEWS_SEND_DRIVER_ANSWERED && event->status == REVIEWS_SEND_HTTP_UNAUTHORIZED;
}

static void reviews_send_parse_answer(const ev_view *view, const outcall_answered_blobs *event,
                                      reviews_send_parse_work *work, reviews_send_parsed *parsed) {
    core_str_t body = reviews_send_body_of(view, event);
    bool parsed_ok = body.ptr != NULL && reviews_send_parse_json(work, body);
    reviews_send_judge_body(event, work, parsed_ok, parsed);
    memset(work->scratch, 0, sizeof work->scratch);
}

void reviews_send_on_answered_blobs(const ev_view *view, const ev_head *head,
                                    const outcall_answered_blobs *event, ev_out *out) {
    const reviews_send_book *book = reviews_send_read_book(view);
    uint32_t room_bytes = 0U;
    reviews_send_parse_work *work = ev_scratch(out, &room_bytes);
    reviews_send_parsed parsed = {0};
    const reviews_send_item *item;
    uint32_t slot;
    (void)head;
    if (book == NULL || event == NULL || work == NULL || room_bytes < sizeof *work) return;
    slot = reviews_send_find_slot_go(book, event->go_seq);
    if (slot == REVIEWS_SEND_NO_SLOT) return;
    item = &book->items[slot];
    memcpy(work->far_hash, item->recipient_blob_hash, SOURCES_HASH_BYTES);
    if (event->outcome == REVIEWS_SEND_DRIVER_ANSWERED) reviews_send_parse_answer(view, event, work, &parsed);
    else parsed.outcome = reviews_send_driver_map(event, &parsed.done_arg);
    if (item->token_step == REVIEWS_SEND_TOKEN_UNASKED && reviews_send_needs_token(event)) {
        (void)reviews_send_emit_call(out, book->last_call, item, SOURCES_OP_REFRESH_TOKEN);
    }
    reviews_send_emit_parsed(out, event, &parsed);
}
