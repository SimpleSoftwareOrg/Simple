#include <string.h>

#include "systems/inbox/sources/telegram_in/src/telegram_in_internal.h"

enum { UPDATE_HAS_ID = 1u << 0, UPDATE_HAS_MESSAGE = 1u << 1, UPDATE_HAS_SECOND_MESSAGE = 1u << 2 };
enum { ERROR_CODE_MAX = 999 };

static bool tok_key_is(const jpull_tok_t *tok, const char *name) {
    return !tok->overlong && core_str_eq(tok->text, core_str_from_cstr(name));
}

static bool save_key_word(const telegram_in_reader *reader, char room[TELEGRAM_IN_KEY_ROOM_BYTES], jpull_tok_t *out_key) {
    *out_key = reader->tok;
    if (reader->tok.overlong || reader->tok.text.len >= TELEGRAM_IN_KEY_ROOM_BYTES) {
        out_key->overlong = true;
        out_key->text = (core_str_t){NULL, 0};
        return true;
    }
    memcpy(room, reader->tok.text.ptr, reader->tok.text.len);
    room[reader->tok.text.len] = '\0';
    out_key->text = (core_str_t){room, reader->tok.text.len};
    return true;
}

static uint16_t sat_inc(uint16_t value) {
    uint32_t next = (uint32_t)value + 1U;
    uint16_t out = 0;
    if (next > UINT16_MAX) return UINT16_MAX;
    memcpy(&out, &next, sizeof out);
    return out;
}

static void fill_ready(const telegram_in_msg *msg, sources_message_ready *ready) {
    memset(ready, 0, sizeof *ready);
    memcpy(ready->ext_id_hash, msg->ext_id_hash, SOURCES_HASH_BYTES);
    memcpy(ready->thread_key_hash, msg->thread_key_hash, SOURCES_HASH_BYTES);
    memcpy(ready->text_hash, msg->text_hash, SOURCES_HASH_BYTES);
    memcpy(ready->sender_hash, msg->sender_hash, SOURCES_HASH_BYTES);
    ready->text_bytes = msg->text_bytes;
    ready->channel = SOURCES_CHANNEL_TELEGRAM;
}

static void fill_span(const telegram_in_parse_work *work, const telegram_in_msg *msg, sources_text_span *span) {
    memset(span, 0, sizeof *span);
    memcpy(span->ext_id_hash, msg->ext_id_hash, SOURCES_HASH_BYTES);
    memcpy(span->text_hash, msg->text_hash, SOURCES_HASH_BYTES);
    memcpy(span->blob_hash, work->blob_hash, SOURCES_HASH_BYTES);
    span->received_utc = msg->has_date != 0 ? msg->date_utc : 0;
    span->offset = msg->text_offset;
    span->raw_bytes = msg->text_raw_bytes;
    span->text_bytes = msg->text_bytes;
    span->in_blob = work->in_blob;
    span->channel = SOURCES_CHANNEL_TELEGRAM;
}

static void record_update_id(telegram_in_parse_sum *sum, int64_t update_id) {
    if (update_id < 0 || update_id == INT64_MAX) return;
    if (sum->has_update_id == 0 || update_id > sum->max_update_id) {
        sum->max_update_id = update_id;
        sum->has_update_id = 1;
    }
}

static bool fill_recipient(const telegram_in_msg *msg, sources_recipient_blob *recipient) {
    memset(recipient, 0, sizeof *recipient);
    if (!telegram_in_chat_blob_hash(msg->chat_id, recipient->blob_hash, &recipient->blob_bytes)) return false;
    memcpy(recipient->thread_key_hash, msg->thread_key_hash, SOURCES_HASH_BYTES);
    memcpy(recipient->recipient_mark_hash, msg->sender_hash, SOURCES_HASH_BYTES);
    recipient->channel = SOURCES_CHANNEL_TELEGRAM;
    return true;
}

static void account_message(const telegram_in_poll *poll, telegram_in_parse_work *work, uint8_t msg_rc) {
    uint16_t slot = work->sum.accepted;
    if (msg_rc == TELEGRAM_IN_MSG_NO_TEXT) {
        work->sum.no_text = sat_inc(work->sum.no_text);
        work->sum.dropped = sat_inc(work->sum.dropped);
        return;
    }
    if (msg_rc != TELEGRAM_IN_MSG_OK || !telegram_in_chat_allowed(poll, work->msg.chat_hash) ||
        slot >= SOURCES_LIMIT_MAX || !fill_recipient(&work->msg, &work->recipient[slot])) {
        work->sum.dropped = sat_inc(work->sum.dropped);
        return;
    }
    fill_ready(&work->msg, &work->ready[slot]);
    fill_span(work, &work->msg, &work->span[slot]);
    work->sum.accepted = sat_inc(slot);
}

static bool handle_update_key(telegram_in_parse_work *work, const jpull_tok_t *key,
                              core_str_t body, uint8_t *flags) {
    jpull_kind_t kind = telegram_in_next_tok(&work->reader);
    if (!tok_key_is(key, "message") && !tok_key_is(key, "channel_post")) {
        return telegram_in_skip_value(&work->reader, kind);
    }
    if (kind != JP_BEGIN_OBJ) return false;
    if ((*flags & UPDATE_HAS_MESSAGE) != 0) {
        *flags |= UPDATE_HAS_SECOND_MESSAGE;
        return telegram_in_skip_value(&work->reader, kind);
    }
    *flags |= UPDATE_HAS_MESSAGE;
    work->msg_rc = telegram_in_parse_message(&work->reader, body, &work->msg);
    return work->msg_rc != TELEGRAM_IN_MSG_BAD;
}

static bool finish_update(const telegram_in_poll *poll, telegram_in_parse_work *work,
                          uint8_t flags, int64_t this_id) {
    if ((flags & UPDATE_HAS_ID) == 0 || this_id < 0 || this_id == INT64_MAX) return false;
    work->sum.updates = sat_inc(work->sum.updates);
    record_update_id(&work->sum, this_id);
    if ((flags & UPDATE_HAS_MESSAGE) == 0 || (flags & UPDATE_HAS_SECOND_MESSAGE) != 0 || this_id < work->start_offset) {
        work->sum.dropped = sat_inc(work->sum.dropped);
        return true;
    }
    account_message(poll, work, work->msg_rc);
    return true;
}

static bool parse_update_obj(const telegram_in_poll *poll, telegram_in_parse_work *work, core_str_t body) {
    char key_room[TELEGRAM_IN_KEY_ROOM_BYTES];
    jpull_tok_t key;
    uint8_t flags = 0;
    int64_t this_id = -1;
    work->msg_rc = TELEGRAM_IN_MSG_DROP;
    for (;;) {
        jpull_kind_t kind = telegram_in_next_tok(&work->reader);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY || !save_key_word(&work->reader, key_room, &key)) return false;
        if (tok_key_is(&key, "update_id")) {
            kind = telegram_in_next_tok(&work->reader);
            if (!telegram_in_read_i64(&work->reader, kind, &this_id) || this_id < 0) return false;
            flags |= UPDATE_HAS_ID;
        } else if (!handle_update_key(work, &key, body, &flags)) {
            return false;
        }
    }
    return finish_update(poll, work, flags, this_id);
}

static bool parse_result_array(const telegram_in_poll *poll, telegram_in_parse_work *work, core_str_t body) {
    for (;;) {
        jpull_kind_t kind = telegram_in_next_tok(&work->reader);
        if (kind == JP_END_ARR) return true;
        if (kind != JP_BEGIN_OBJ || work->sum.updates >= SOURCES_LIMIT_MAX) return false;
        if (!parse_update_obj(poll, work, body)) return false;
    }
}

static bool parse_parameters(telegram_in_parse_work *work) {
    for (;;) {
        jpull_kind_t kind = telegram_in_next_tok(&work->reader);
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY) return false;
        bool is_retry = tok_key_is(&work->reader.tok, "retry_after");
        kind = telegram_in_next_tok(&work->reader);
        if (is_retry) {
            uint64_t retry = 0;
            uint32_t clamped = 0;
            if (!telegram_in_read_u64(&work->reader, kind, SOURCES_RETRY_AFTER_MAX_S, &retry)) return false;
            memcpy(&clamped, &retry, sizeof clamped);
            work->sum.retry_after_s = clamped;
        } else if (!telegram_in_skip_value(&work->reader, kind)) {
            return false;
        }
    }
}

static bool parse_root_scalar(telegram_in_parse_work *work, const jpull_tok_t *key, jpull_kind_t kind) {
    if (tok_key_is(key, "ok")) {
        if (kind != JP_TRUE && kind != JP_FALSE) return false;
        work->sum.has_ok = 1;
        work->sum.ok_flag = kind == JP_TRUE ? 1U : 0U;
        return true;
    }
    if (tok_key_is(key, "error_code")) {
        uint64_t code = 0;
        uint32_t saved = 0;
        if (!telegram_in_read_u64(&work->reader, kind, ERROR_CODE_MAX, &code)) return false;
        memcpy(&saved, &code, sizeof saved);
        work->sum.error_code = saved;
        return true;
    }
    if (tok_key_is(key, "parameters")) return kind == JP_BEGIN_OBJ && parse_parameters(work);
    return telegram_in_skip_value(&work->reader, kind);
}

static bool handle_root_key(const telegram_in_poll *poll, telegram_in_parse_work *work,
                            const jpull_tok_t *key, core_str_t body) {
    jpull_kind_t kind = telegram_in_next_tok(&work->reader);
    if (tok_key_is(key, "result")) {
        if (kind != JP_BEGIN_ARR) return false;
        work->sum.has_result = 1;
        return parse_result_array(poll, work, body);
    }
    return parse_root_scalar(work, key, kind);
}

static bool parse_envelope(const telegram_in_poll *poll, telegram_in_parse_work *work, core_str_t body) {
    char key_room[TELEGRAM_IN_KEY_ROOM_BYTES];
    jpull_tok_t key;
    if (!telegram_in_reader_open(&work->reader, body)) return false;
    if (telegram_in_next_tok(&work->reader) != JP_BEGIN_OBJ) return false;
    for (;;) {
        jpull_kind_t kind = telegram_in_next_tok(&work->reader);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY || !save_key_word(&work->reader, key_room, &key)) return false;
        if (!handle_root_key(poll, work, &key, body)) return false;
    }
    return telegram_in_next_tok(&work->reader) == JP_END && work->sum.has_ok != 0;
}

static uint8_t stop_reason_of(uint16_t status, uint32_t error_code) {
    if (status == TELEGRAM_IN_HTTP_CONFLICT || error_code == TELEGRAM_IN_HTTP_CONFLICT) {
        return SOURCES_STOP_CONFLICT;
    }
    if (status == TELEGRAM_IN_HTTP_UNAUTHORIZED || error_code == TELEGRAM_IN_HTTP_UNAUTHORIZED) {
        return SOURCES_STOP_UNAUTHORIZED;
    }
    return SOURCES_STOP_NONE;
}

static uint8_t outcome_of(uint16_t status, const telegram_in_parse_sum *sum, bool parsed_ok) {
    uint8_t stop = stop_reason_of(status, sum->error_code);
    if (stop == SOURCES_STOP_UNAUTHORIZED) return OUTCALL_OUTCOME_UNAUTHORIZED;
    if (stop == SOURCES_STOP_CONFLICT) return OUTCALL_OUTCOME_REFUSED;
    if (status == TELEGRAM_IN_HTTP_LIMITED || sum->error_code == TELEGRAM_IN_HTTP_LIMITED) {
        return OUTCALL_OUTCOME_LIMITED;
    }
    if (!parsed_ok || status != TELEGRAM_IN_HTTP_OK || sum->ok_flag == 0 || sum->has_result == 0) {
        return OUTCALL_OUTCOME_BAD_ANSWER;
    }
    return OUTCALL_OUTCOME_OK;
}

static uint8_t driver_to_outcome(uint8_t driver_outcome) {
    if (driver_outcome == TELEGRAM_IN_DRIVER_UNREACHABLE || driver_outcome == TELEGRAM_IN_DRIVER_TLS) {
        return OUTCALL_OUTCOME_UNREACHABLE;
    }
    if (driver_outcome == TELEGRAM_IN_DRIVER_TIMEOUT) return OUTCALL_OUTCOME_TIMEOUT;
    if (driver_outcome == TELEGRAM_IN_DRIVER_TOO_LARGE || driver_outcome == TELEGRAM_IN_DRIVER_NO_ROOM) {
        return OUTCALL_OUTCOME_TOO_LARGE;
    }
    if (driver_outcome == TELEGRAM_IN_DRIVER_BAD_ANSWER) return OUTCALL_OUTCOME_BAD_ANSWER;
    if (driver_outcome == TELEGRAM_IN_DRIVER_NO_SECRET) return OUTCALL_OUTCOME_NOT_CONFIGURED;
    if (driver_outcome == TELEGRAM_IN_DRIVER_BUSY) return OUTCALL_OUTCOME_LIMITED;
    return OUTCALL_OUTCOME_UNKNOWN;
}

static core_str_t read_answer_body(const ev_view *view, const outcall_answered *event) {
    uint32_t bytes = 0;
    const unsigned char *body;
    if (event->in_blob != 0) {
        body = ev_view_blob(view, event->blob_hash, &bytes);
        return body == NULL ? (core_str_t){NULL, 0} : (core_str_t){(const char *)body, bytes};
    }
    if (event->body_bytes == 0) return (core_str_t){"", 0};
    body = ev_view_tail(view, &bytes);
    if (body == NULL || event->body_bytes > bytes) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)body, event->body_bytes};
}

static int64_t emit_offset_and_stop(const telegram_in_poll *poll, const telegram_in_parse_work *work, ev_out *out) {
    int64_t next_offset = work->start_offset;
    uint8_t stop = stop_reason_of(work->status, work->sum.error_code);
    uint8_t already_stopped = SOURCES_STOP_NONE;
    if (work->outcome == OUTCALL_OUTCOME_OK && work->sum.has_update_id != 0 &&
        work->sum.max_update_id >= work->start_offset && work->sum.max_update_id < INT64_MAX) {
        next_offset = work->sum.max_update_id + 1;
        sources_offset_advanced adv = {.offset = next_offset, .call = work->call};
        telegram_in_emit_offset_advanced(out, &adv);
    }
    if (stop != SOURCES_STOP_NONE && !telegram_in_stopped(poll, &already_stopped)) {
        sources_stopped stopped = {.call = work->call, .http_status = work->status,
                                   .reason = stop, .channel = SOURCES_CHANNEL_TELEGRAM};
        telegram_in_emit_stopped(out, &stopped);
    }
    return next_offset;
}

static void emit_staged_messages(const telegram_in_parse_work *work, ev_out *out) {
    for (uint16_t index = 0; index < work->sum.accepted; index++) {
        if (!telegram_in_emit_message_ready(out, &work->ready[index])) return;
        if (!telegram_in_emit_text_span(out, &work->span[index])) return;
        telegram_in_emit_recipient_blob(out, &work->recipient[index]);
    }
}

static sources_poll_ended build_ended(const telegram_in_parse_work *work, int64_t next_offset, uint32_t retry_s) {
    return (sources_poll_ended){.next_offset = next_offset, .call = work->call, .retry_after_s = retry_s,
                                .updates = work->sum.updates, .accepted = work->sum.accepted,
                                .dropped = work->sum.dropped, .no_text = work->sum.no_text,
                                .http_status = work->status, .outcome = work->outcome};
}

static void emit_finish(const telegram_in_poll *poll, const telegram_in_parse_work *work, ev_out *out) {
    uint8_t stop = stop_reason_of(work->status, work->sum.error_code);
    uint32_t retry_s = work->outcome == OUTCALL_OUTCOME_LIMITED
                           ? telegram_in_clamp_retry(work->sum.retry_after_s, work->event_retry_s)
                           : 0U;
    if (work->outcome == OUTCALL_OUTCOME_OK) emit_staged_messages(work, out);
    int64_t next_offset = emit_offset_and_stop(poll, work, out);
    sources_poll_ended ended = build_ended(work, next_offset, retry_s);
    telegram_in_done_arg done_arg = {.next_offset = next_offset, .updates = work->sum.updates,
                                     .accepted = work->sum.accepted, .dropped = work->sum.dropped,
                                     .no_text = work->sum.no_text, .stopped_reason = stop};
    outcall_result result = {.go_seq = work->go_seq, .retry_after_s = retry_s,
                             .http_status = work->status, .outcome = work->outcome, .exchanged = work->exchanged};
    memcpy(result.done_arg, &done_arg, sizeof done_arg);
    telegram_in_emit_poll_ended(out, &ended);
    telegram_in_emit_result(out, &result);
}

static void init_work(const telegram_in_poll *poll, const outcall_answered *event, telegram_in_parse_work *work) {
    memset(work, 0, sizeof *work);
    work->call = poll->call;
    work->start_offset = telegram_in_offset(poll);
    work->go_seq = event->go_seq;
    work->event_retry_s = event->retry_after_s;
    work->status = event->status;
    work->exchanged = event->exchanged;
    work->in_blob = event->in_blob != 0 ? 1U : 0U;
    if (work->in_blob != 0) memcpy(work->blob_hash, event->blob_hash, SOURCES_HASH_BYTES);
}

void telegram_in_on_outcall_answered(const ev_view *view, const ev_head *head,
                                     const outcall_answered *event, ev_out *out) {
    const telegram_in_poll *poll = telegram_in_read_poll(view);
    uint32_t room_bytes = 0;
    telegram_in_parse_work *work = ev_scratch(out, &room_bytes);
    (void)head;
    if (poll == NULL || event == NULL || work == NULL || room_bytes < sizeof *work) return;
    if (poll->in_flight == 0 || poll->go_active == 0 || event->go_seq != poll->go_seq) return;
    init_work(poll, event, work);
    if (event->outcome != TELEGRAM_IN_DRIVER_ANSWERED) {
        work->outcome = driver_to_outcome(event->outcome);
        emit_finish(poll, work, out);
        return;
    }
    core_str_t body = read_answer_body(view, event);
    bool parsed_ok = body.ptr != NULL && parse_envelope(poll, work, body);
    work->outcome = outcome_of(event->status, &work->sum, parsed_ok);
    memset(work->reader.text, 0, sizeof work->reader.text);
    emit_finish(poll, work, out);
}
