#include <string.h>

#include "systems/inbox/sources/submit_ask/src/submit_ask_internal.h"

static void submit_ask_emit_call_reply_text(const call_request *call, const submit_ask_answer_spec *spec,
                                            ev_out *out) {
    uint32_t len = 0;
    call_reply reply;
    unsigned char *tail = NULL;
    if (!submit_ask_narrow_u32(spec->text.len, &len)) return;
    reply = (call_reply){.conn = call->ticket.conn, .is_error = spec->is_error,
                         .overflow = 0, .rows = spec->rows, .bytes = len};
    tail = submit_ask_emit_call_reply(out, &reply, len);
    if (tail == NULL) return;
    if (len > 0 && spec->text.ptr != NULL) memcpy(tail, spec->text.ptr, len);
    ev_commit(out);
}

void submit_ask_answer(const call_request *call, const submit_ask_answer_spec *spec, ev_out *out) {
    uint32_t len = 0;
    uint16_t len_u16 = 0;
    sources_submit_answered event;
    unsigned char *tail = NULL;
    if (spec->text.len > SOURCES_SUBMIT_ANSWERED_TEXT_MAX) return;
    if (!submit_ask_narrow_u32(spec->text.len, &len) || !submit_ask_narrow_u16(len, &len_u16)) return;
    event = (sources_submit_answered){.call = *call, .known_bits = spec->known_bits,
                                      .text_bytes = len_u16, .outcome = spec->outcome,
                                      .reason = spec->reason};
    tail = submit_ask_emit_submit_answered(out, &event, len);
    if (tail == NULL) return;
    if (len > 0 && spec->text.ptr != NULL) memcpy(tail, spec->text.ptr, len);
    ev_commit(out);
    submit_ask_emit_call_reply_text(call, spec, out);
}

void submit_ask_refuse(const submit_ask_run *run, uint8_t reason, bool record_event) {
    const char *text = submit_ask_reason_text(reason);
    uint8_t outcome = reason == SOURCES_SUBMIT_REASON_UNAVAILABLE ? SOURCES_SUBMIT_OUTCOME_BROKEN
                                                                  : SOURCES_SUBMIT_OUTCOME_REFUSED;
    uint8_t tool_u8 = 0;
    submit_ask_answer_spec spec = {.outcome = outcome, .reason = reason, .known_bits = 0,
                                   .is_error = 1, .rows = 0, .text = core_str_from_cstr(text)};
    if (record_event && submit_ask_narrow_u8(run->call->ticket.tool, &tool_u8)) {
        sources_submit_refused refused = {.reason = reason, .tool = tool_u8};
        memcpy(refused.worker_hash, run->worker_hash, SOURCES_HASH_BYTES);
        (void)submit_ask_emit_submit_refused(run->out, &refused);
    }
    submit_ask_answer(run->call, &spec, run->out);
}

void submit_ask_broken(const call_request *call, ev_out *out) {
    const char *text = submit_ask_reason_text(SOURCES_SUBMIT_REASON_UNAVAILABLE);
    submit_ask_answer_spec spec = {.outcome = SOURCES_SUBMIT_OUTCOME_BROKEN,
                                   .reason = SOURCES_SUBMIT_REASON_UNAVAILABLE, .known_bits = 0,
                                   .is_error = 1, .rows = 0, .text = core_str_from_cstr(text)};
    submit_ask_answer(call, &spec, out);
}
