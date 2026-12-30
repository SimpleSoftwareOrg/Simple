#include <string.h>

#include "lib/fmt/httpdef/httpdef.h"
#include "systems/inbox/sources/hooks_send/src/hooks_send_internal.h"

static core_str_t hooks_send_body_of(const ev_view *view, const outcall_answered_blobs *event) {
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

typedef struct hooks_send_parsed {
    hooks_send_done_arg done_arg;
    uint32_t retry_s;
    uint8_t outcome;
    uint8_t reserved[3];
} hooks_send_parsed;

static void hooks_send_emit_parsed(ev_out *out, const outcall_answered_blobs *event,
                                   const hooks_send_parsed *parsed) {
    outcall_result result;
    memset(&result, 0, sizeof result);
    result.go_seq = event->go_seq;
    result.retry_after_s = parsed->retry_s;
    result.http_status = event->status <= OUTCALL_STATUS_MAX ? event->status : 0U;
    result.outcome = parsed->outcome;
    result.exchanged = event->exchanged != 0U ? 1U : 0U;
    if (parsed->outcome == OUTCALL_OUTCOME_NOT_CONFIGURED || event->outcome == HOOKS_SEND_DRIVER_BAD_BLOB ||
        event->outcome == HOOKS_SEND_DRIVER_BUSY) {
        result.exchanged = 0U;
    }
    memcpy(result.done_arg, &parsed->done_arg, sizeof parsed->done_arg);
    hooks_send_emit_result(out, &result);
}

static uint8_t hooks_send_driver_other(uint8_t drv, hooks_send_done_arg *done_arg) {
    if (drv == HOOKS_SEND_DRIVER_NO_SECRET) {
        done_arg->fail_reason = SOURCES_SEND_FAIL_BAD_CONFIG;
        return OUTCALL_OUTCOME_NOT_CONFIGURED;
    }
    if (drv == HOOKS_SEND_DRIVER_BAD_BLOB || drv == HOOKS_SEND_DRIVER_BUSY) {
        done_arg->fail_reason = SOURCES_SEND_FAIL_NOT_SENT;
        return OUTCALL_OUTCOME_REFUSED;
    }
    if (drv == HOOKS_SEND_DRIVER_AGAIN) {
        done_arg->unk_reason = SOURCES_SEND_UNK_RESTART;
        return OUTCALL_OUTCOME_UNKNOWN;
    }
    done_arg->unk_reason = SOURCES_SEND_UNK_BAD_ANSWER;
    return drv == HOOKS_SEND_DRIVER_TOO_LARGE || drv == HOOKS_SEND_DRIVER_NO_ROOM
               ? OUTCALL_OUTCOME_TOO_LARGE : OUTCALL_OUTCOME_BAD_ANSWER;
}

static uint8_t hooks_send_driver_map(const outcall_answered_blobs *event, hooks_send_done_arg *done_arg) {
    uint8_t drv = event->outcome;
    if (drv == HOOKS_SEND_DRIVER_UNREACHABLE || drv == HOOKS_SEND_DRIVER_TLS) {
        if (event->exchanged == 0U) done_arg->fail_reason = SOURCES_SEND_FAIL_UNREACHABLE;
        else done_arg->unk_reason = SOURCES_SEND_UNK_BAD_ANSWER;
        return OUTCALL_OUTCOME_UNREACHABLE;
    }
    if (drv == HOOKS_SEND_DRIVER_TIMEOUT) {
        if (event->exchanged == 0U) done_arg->fail_reason = SOURCES_SEND_FAIL_NOT_SENT;
        else done_arg->unk_reason = SOURCES_SEND_UNK_TIMEOUT;
        return OUTCALL_OUTCOME_TIMEOUT;
    }
    return hooks_send_driver_other(drv, done_arg);
}

static bool hooks_send_auth_code(uint32_t code) {
    return code == HOOKS_SEND_ERR_TOKEN || code == HOOKS_SEND_ERR_PERMISSION ||
           (code >= HOOKS_SEND_ERR_PERM_FIRST && code <= HOOKS_SEND_ERR_PERM_LAST);
}

static bool hooks_send_rate_code(uint32_t code) {
    return code == HOOKS_SEND_ERR_RATE_APP || code == HOOKS_SEND_ERR_RATE_USER ||
           code == HOOKS_SEND_ERR_RATE_PAGE || code == HOOKS_SEND_ERR_RATE_CUSTOM;
}

static uint8_t hooks_send_http_refusal(uint32_t code, hooks_send_done_arg *done_arg) {
    done_arg->fail_reason = SOURCES_SEND_FAIL_REFUSED;
    return code == HOOKS_SEND_HTTP_TOO_LARGE ? OUTCALL_OUTCOME_TOO_LARGE : OUTCALL_OUTCOME_REFUSED;
}

static uint8_t hooks_send_http_limit(uint32_t code, hooks_send_done_arg *done_arg) {
    if (code != HOOKS_SEND_HTTP_TOO_MANY && !hooks_send_rate_code(code)) return 0U;
    done_arg->fail_reason = SOURCES_SEND_FAIL_REFUSED;
    return OUTCALL_OUTCOME_LIMITED;
}

static bool hooks_send_http_auth(uint32_t code, bool from_error) {
    if (code == HOOKS_SEND_HTTP_UNAUTHORIZED || code == HOOKS_SEND_HTTP_FORBIDDEN) return true;
    return from_error && hooks_send_auth_code(code);
}

static uint8_t hooks_send_http_server(uint32_t code) {
    return code >= HTTP_STATUS_SERVER_ERROR_FIRST && code <= HTTP_STATUS_LAST ? OUTCALL_OUTCOME_UNKNOWN : 0U;
}

static uint8_t hooks_send_http_auth_class(uint32_t code, bool from_error, hooks_send_done_arg *done_arg) {
    if (!hooks_send_http_auth(code, from_error)) return 0U;
    done_arg->fail_reason = SOURCES_SEND_FAIL_BAD_CONFIG;
    return OUTCALL_OUTCOME_UNAUTHORIZED;
}

static uint8_t hooks_send_http_body_class(uint32_t code, bool from_error) {
    if (!from_error && code == HOOKS_SEND_HTTP_OK) return OUTCALL_OUTCOME_BAD_ANSWER;
    return 0U;
}

static uint8_t hooks_send_http_refused(uint32_t code, bool from_error, hooks_send_done_arg *done_arg) {
    if (from_error && (code == HOOKS_SEND_ERR_PARAM || code == HOOKS_SEND_ERR_POLICY)) {
        return hooks_send_http_refusal(code, done_arg);
    }
    if (!from_error && code >= HTTP_STATUS_BAD_REQUEST && code < HTTP_STATUS_SERVER_ERROR_FIRST) return hooks_send_http_refusal(code, done_arg);
    return 0U;
}

static uint8_t hooks_send_http_class(uint32_t code, bool from_error, hooks_send_done_arg *done_arg) {
    uint8_t outcome = hooks_send_http_limit(code, done_arg);
    if (outcome != 0U) return outcome;
    outcome = hooks_send_http_auth_class(code, from_error, done_arg);
    if (outcome != 0U) return outcome;
    outcome = hooks_send_http_server(code);
    if (outcome != 0U) {
        done_arg->unk_reason = SOURCES_SEND_UNK_BAD_ANSWER;
        return outcome;
    }
    outcome = hooks_send_http_body_class(code, from_error);
    if (outcome != 0U) {
        done_arg->unk_reason = SOURCES_SEND_UNK_BAD_ANSWER;
        return outcome;
    }
    outcome = hooks_send_http_refused(code, from_error, done_arg);
    if (outcome != 0U) return outcome;
    done_arg->unk_reason = SOURCES_SEND_UNK_BAD_ANSWER;
    return OUTCALL_OUTCOME_UNKNOWN;
}

static bool hooks_send_has_reply_id(const hooks_send_parse_work *work) {
    if (hooks_send_operation_is_message(work->operation)) return work->doc.message_id_state != 0U;
    return work->doc.id_state != 0U;
}

static bool hooks_send_confirmed_ok(const outcall_answered_blobs *event,
                                    const hooks_send_parse_work *work, bool parsed_ok) {
    if (!parsed_ok || event->status != HOOKS_SEND_HTTP_OK) return false;
    return work->doc.has_error == 0U && hooks_send_has_reply_id(work);
}

static core_str_t hooks_send_pick_reply_id(const hooks_send_parse_work *work) {
    if (hooks_send_operation_is_message(work->operation)) {
        return (core_str_t){work->doc.message_id_text, work->doc.message_id_len};
    }
    return (core_str_t){work->doc.reply_id_text, work->doc.id_len};
}

static bool hooks_send_accept_answer(const outcall_answered_blobs *event,
                                     const hooks_send_parse_work *work, bool parsed_ok,
                                     hooks_send_parsed *parsed) {
    core_str_t reply_id;
    if (!hooks_send_confirmed_ok(event, work, parsed_ok)) return false;
    reply_id = hooks_send_pick_reply_id(work);
    if (!hooks_send_far_id_hash(reply_id, parsed->done_arg.far_id_hash)) return false;
    parsed->done_arg.has_far_id = 1U;
    parsed->outcome = OUTCALL_OUTCOME_OK;
    return true;
}

static void hooks_send_judge_body(const outcall_answered_blobs *event, const hooks_send_parse_work *work,
                                  bool parsed_ok, ev_out *out) {
    const hooks_send_json_doc *doc = &work->doc;
    hooks_send_parsed parsed = {0};
    uint32_t code;
    if (hooks_send_accept_answer(event, work, parsed_ok, &parsed)) {
        hooks_send_emit_parsed(out, event, &parsed);
        return;
    }
    bool from_error = event->status < HTTP_STATUS_SERVER_ERROR_FIRST && parsed_ok && doc->has_error != 0U &&
                      doc->has_error_code != 0U;
    code = from_error ? doc->error_code : (uint32_t)event->status;
    parsed.outcome = hooks_send_http_class(code, from_error, &parsed.done_arg);
    if (parsed.outcome == OUTCALL_OUTCOME_LIMITED) {
        parsed.retry_s = hooks_send_clamp_retry(event->retry_after_s, 0U);
    }
    hooks_send_emit_parsed(out, event, &parsed);
}

static void hooks_send_emit_driver_err(const outcall_answered_blobs *event, ev_out *out) {
    hooks_send_parsed parsed = {0};
    parsed.outcome = hooks_send_driver_map(event, &parsed.done_arg);
    hooks_send_emit_parsed(out, event, &parsed);
}

static void hooks_send_parse_answer(const ev_view *view, const outcall_answered_blobs *event,
                                    hooks_send_parse_work *work, ev_out *out) {
    core_str_t body = hooks_send_body_of(view, event);
    bool parsed_ok = body.ptr != NULL && hooks_send_parse_json(work, body);
    hooks_send_judge_body(event, work, parsed_ok, out);
    memset(work->scratch, 0, sizeof work->scratch);
    memset(&work->doc, 0, sizeof work->doc);
}

void hooks_send_on_answered_blobs(const ev_view *view, const ev_head *head,
                                  const outcall_answered_blobs *event, ev_out *out) {
    const hooks_send_book *book = hooks_send_read_book(view);
    uint32_t room_bytes = 0U;
    hooks_send_parse_work *work = ev_scratch(out, &room_bytes);
    uint32_t slot;
    (void)head;
    if (book == NULL || event == NULL || work == NULL || room_bytes < sizeof *work) return;
    slot = hooks_send_find_slot_go(book, event->go_seq);
    if (slot == HOOKS_SEND_NO_SLOT) return;
    if (event->outcome != HOOKS_SEND_DRIVER_ANSWERED) {
        hooks_send_emit_driver_err(event, out);
        return;
    }
    work->operation = book->items[slot].operation;
    hooks_send_parse_answer(view, event, work, out);
}
