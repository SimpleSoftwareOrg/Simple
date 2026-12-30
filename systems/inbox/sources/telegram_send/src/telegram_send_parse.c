#include <string.h>

#include "lib/fmt/httpdef/httpdef.h"
#include "systems/inbox/sources/telegram_send/src/telegram_send_internal.h"

static core_str_t telegram_send_body_of(const ev_view *view, const outcall_answered_blobs *event) {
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

typedef struct telegram_send_parsed {
    telegram_send_done_arg done_arg;
    uint32_t retry_s;
    uint8_t outcome;
    uint8_t reserved[3];
} telegram_send_parsed;

static bool telegram_send_never_left(uint8_t drv) {
    if (drv == TELEGRAM_SEND_DRIVER_KEY_LOCKED || drv == TELEGRAM_SEND_DRIVER_KEY_AWAY) return true;
    return drv == TELEGRAM_SEND_DRIVER_BAD_BLOB || drv == TELEGRAM_SEND_DRIVER_BUSY;
}

static void telegram_send_emit_parsed(ev_out *out, const outcall_answered_blobs *event,
                                      const telegram_send_parsed *parsed) {
    outcall_result result;
    memset(&result, 0, sizeof result);
    result.go_seq = event->go_seq;
    result.retry_after_s = parsed->retry_s;
    result.http_status = event->status <= OUTCALL_STATUS_MAX ? event->status : 0U;
    result.outcome = parsed->outcome;
    result.exchanged = event->exchanged != 0U ? 1U : 0U;
    if (parsed->outcome == OUTCALL_OUTCOME_NOT_CONFIGURED || telegram_send_never_left(event->outcome)) {
        result.exchanged = 0U;
    }
    memcpy(result.done_arg, &parsed->done_arg, sizeof parsed->done_arg);
    telegram_send_emit_result(out, &result);
}

static uint8_t telegram_send_driver_other(uint8_t drv, telegram_send_done_arg *done_arg) {
    if (drv == TELEGRAM_SEND_DRIVER_NO_SECRET) {
        done_arg->fail_reason = SOURCES_SEND_FAIL_BAD_CONFIG;
        return OUTCALL_OUTCOME_NOT_CONFIGURED;
    }
    if (telegram_send_never_left(drv)) {
        done_arg->fail_reason = SOURCES_SEND_FAIL_NOT_SENT;
        return OUTCALL_OUTCOME_REFUSED;
    }
    if (drv == TELEGRAM_SEND_DRIVER_AGAIN) {
        done_arg->unk_reason = SOURCES_SEND_UNK_RESTART;
        return OUTCALL_OUTCOME_UNKNOWN;
    }
    done_arg->unk_reason = SOURCES_SEND_UNK_BAD_ANSWER;
    return drv == TELEGRAM_SEND_DRIVER_TOO_LARGE || drv == TELEGRAM_SEND_DRIVER_NO_ROOM
               ? OUTCALL_OUTCOME_TOO_LARGE : OUTCALL_OUTCOME_BAD_ANSWER;
}

static uint8_t telegram_send_driver_map(const outcall_answered_blobs *event, telegram_send_done_arg *done_arg) {
    uint8_t drv = event->outcome;
    if (drv == TELEGRAM_SEND_DRIVER_UNREACHABLE || drv == TELEGRAM_SEND_DRIVER_TLS) {
        if (event->exchanged == 0U) done_arg->fail_reason = SOURCES_SEND_FAIL_UNREACHABLE;
        else done_arg->unk_reason = SOURCES_SEND_UNK_BAD_ANSWER;
        return OUTCALL_OUTCOME_UNREACHABLE;
    }
    if (drv == TELEGRAM_SEND_DRIVER_TIMEOUT) {
        if (event->exchanged == 0U) done_arg->fail_reason = SOURCES_SEND_FAIL_NOT_SENT;
        else done_arg->unk_reason = SOURCES_SEND_UNK_TIMEOUT;
        return OUTCALL_OUTCOME_TIMEOUT;
    }
    return telegram_send_driver_other(drv, done_arg);
}

static bool telegram_send_is_refusal(uint32_t code) {
    if (code == TELEGRAM_SEND_HTTP_BAD_REQUEST || code == TELEGRAM_SEND_HTTP_NOT_FOUND) return true;
    if (code == TELEGRAM_SEND_HTTP_NOT_ACCEPTABLE || code == TELEGRAM_SEND_HTTP_UNSUPPORTED) return true;
    return code == TELEGRAM_SEND_HTTP_UNPROCESSABLE;
}

static uint8_t telegram_send_http_class(uint32_t code, telegram_send_done_arg *done_arg) {
    if (code == TELEGRAM_SEND_HTTP_TOO_MANY) {
        done_arg->fail_reason = SOURCES_SEND_FAIL_REFUSED;
        return OUTCALL_OUTCOME_LIMITED;
    }
    if (code == TELEGRAM_SEND_HTTP_UNAUTHORIZED || code == TELEGRAM_SEND_HTTP_FORBIDDEN) {
        done_arg->fail_reason = SOURCES_SEND_FAIL_BAD_CONFIG;
        return OUTCALL_OUTCOME_UNAUTHORIZED;
    }
    if (code == TELEGRAM_SEND_HTTP_TOO_LARGE || telegram_send_is_refusal(code)) {
        done_arg->fail_reason = SOURCES_SEND_FAIL_REFUSED;
        return code == TELEGRAM_SEND_HTTP_TOO_LARGE ? OUTCALL_OUTCOME_TOO_LARGE : OUTCALL_OUTCOME_REFUSED;
    }
    done_arg->unk_reason = SOURCES_SEND_UNK_BAD_ANSWER;
    return code >= HTTP_STATUS_SERVER_ERROR_FIRST && code <= HTTP_STATUS_LAST ? OUTCALL_OUTCOME_UNKNOWN : OUTCALL_OUTCOME_BAD_ANSWER;
}

static bool telegram_send_confirmed_ok(const outcall_answered_blobs *event,
                                       const telegram_send_json_doc *doc, bool parsed_ok) {
    if (!parsed_ok || event->status != TELEGRAM_SEND_HTTP_OK) return false;
    return doc->ok_state == TELEGRAM_SEND_SAID_OK && doc->result_kind == 1U && doc->has_message_id != 0U;
}

static uint32_t telegram_send_code_of(const outcall_answered_blobs *event, const telegram_send_json_doc *doc,
                                      bool parsed_ok) {
    if (event->status >= HTTP_STATUS_SERVER_ERROR_FIRST || !parsed_ok) return event->status;
    return doc->ok_state == TELEGRAM_SEND_SAID_NOT_OK && doc->has_error_code != 0U ? doc->error_code : event->status;
}

static void telegram_send_judge_body(const outcall_answered_blobs *event, const telegram_send_json_doc *doc,
                                     bool parsed_ok, ev_out *out) {
    telegram_send_parsed parsed = {0};
    if (telegram_send_confirmed_ok(event, doc, parsed_ok) &&
        telegram_send_far_id_hash(doc->message_id, parsed.done_arg.far_id_hash)) {
        parsed.done_arg.has_far_id = 1U;
        parsed.outcome = OUTCALL_OUTCOME_OK;
        telegram_send_emit_parsed(out, event, &parsed);
        return;
    }
    parsed.outcome = telegram_send_http_class(telegram_send_code_of(event, doc, parsed_ok), &parsed.done_arg);
    if (parsed.outcome == OUTCALL_OUTCOME_LIMITED) {
        parsed.retry_s = telegram_send_clamp_retry(event->retry_after_s, parsed_ok ? doc->retry_after_s : 0U);
    }
    telegram_send_emit_parsed(out, event, &parsed);
}

static void telegram_send_emit_driver_err(const outcall_answered_blobs *event, ev_out *out) {
    telegram_send_parsed parsed = {0};
    parsed.outcome = telegram_send_driver_map(event, &parsed.done_arg);
    telegram_send_emit_parsed(out, event, &parsed);
}

void telegram_send_on_answered_blobs(const ev_view *view, const ev_head *head,
                                     const outcall_answered_blobs *event, ev_out *out) {
    const telegram_send_book *book = telegram_send_read_book(view);
    uint32_t room_bytes = 0U;
    telegram_send_parse_work *work = ev_scratch(out, &room_bytes);
    core_str_t body;
    bool parsed_ok;
    (void)head;
    if (book == NULL || event == NULL || work == NULL || room_bytes < sizeof *work) return;
    if (telegram_send_find_slot_go(book, event->go_seq) == TELEGRAM_SEND_NO_SLOT) return;
    if (event->outcome != TELEGRAM_SEND_DRIVER_ANSWERED) {
        telegram_send_emit_driver_err(event, out);
        return;
    }
    body = telegram_send_body_of(view, event);
    parsed_ok = body.ptr != NULL && telegram_send_parse_json(work, body);
    telegram_send_judge_body(event, &work->doc, parsed_ok, out);
    memset(work->scratch, 0, sizeof work->scratch);
}
