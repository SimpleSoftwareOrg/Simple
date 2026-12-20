#include <string.h>

#include "systems/posting/channels/instagram/src/instagram_glue.h"

static instagram_request_work *req_work_of(ev_out *out) {
    uint32_t bytes = 0;
    void *scratch = ev_scratch(out, &bytes);
    if (scratch == NULL || bytes < sizeof(instagram_request_work)) return NULL;
    return scratch;
}

static instagram_parse_work *parse_work_of(ev_out *out) {
    uint32_t bytes = 0;
    void *scratch = ev_scratch(out, &bytes);
    if (scratch == NULL || bytes < sizeof(instagram_parse_work)) return NULL;
    return scratch;
}

static void emit_refused(ev_out *out, const ev_head *head, instagram_refuse_reason reason) {
    outcall_result result;
    channels_done_arg done;
    memset(&result, 0, sizeof result);
    memset(&done, 0, sizeof done);
    done.flags = CHANNELS_DONE_FLAG_NOT_SENT;
    done.error_code = (uint32_t)reason;
    result.go_seq = head->seq;
    result.outcome = reason == INSTAGRAM_REFUSE_BODY_TOO_LONG ? OUTCALL_OUTCOME_TOO_LARGE : OUTCALL_OUTCOME_REFUSED;
    memcpy(result.done_arg, &done, sizeof done);
    (void)instagram_emit_result(out, &result);
}

void instagram_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    instagram_request_work *work = req_work_of(out);
    instagram_refuse_reason reason = INSTAGRAM_REFUSE_NONE;
    outcall_request fixed;
    unsigned char *tail;
    uint32_t tail_len;
    if (!instagram_req_build_into(work, instagram_read_context(view), event, &reason)) {
        emit_refused(out, head, reason);
        return;
    }
    tail_len = instagram_req_tail_bytes(work, event->operation);
    if (tail_len > OUTCALL_TAIL_MAX) { emit_refused(out, head, INSTAGRAM_REFUSE_BODY_TOO_LONG); return; }
    instagram_req_fixed_of(work, head, event, &fixed);
    tail = instagram_emit_request(out, &fixed, tail_len);
    if (tail == NULL) return;
    instagram_req_tail_of(work, event->operation, tail);
    ev_commit(out);
}

static const instagram_call_record *find_call(const instagram_calls *calls, uint64_t go_seq) {
    for (size_t idx = 0; idx < INSTAGRAM_CALLS_MAX; idx++) {
        const instagram_call_record *row = &calls->rows[idx];
        if (row->go_seq == go_seq && go_seq != 0 && row->answered == 0) return row;
    }
    return NULL;
}

static core_str_t body_of(const ev_view *view, const outcall_answered *event) {
    uint32_t bytes = 0;
    const unsigned char *raw;
    if (event->in_blob != 0) {
        raw = ev_view_blob(view, event->blob_hash, &bytes);
        return raw == NULL ? (core_str_t){NULL, 0} : (core_str_t){(const char *)raw, bytes};
    }
    if (event->body_bytes == 0) return (core_str_t){"", 0};
    raw = ev_view_tail(view, &bytes);
    if (raw == NULL || event->body_bytes > bytes) return (core_str_t){NULL, 0};
    return (core_str_t){(const char *)raw, event->body_bytes};
}

void instagram_on_answered(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out) {
    const instagram_calls *calls = instagram_read_calls(view);
    const instagram_call_record *row;
    instagram_parse_work *work = parse_work_of(out);
    instagram_parse_input input;
    (void)head;
    if (calls == NULL || event->go_seq == 0 || work == NULL) return;
    row = find_call(calls, event->go_seq);
    if (row == NULL) return;
    input.record = row;
    input.target = calls->target.has_target != 0 ? &calls->target : NULL;
    input.event = event;
    void *raw_scratch = work;
    input.scratch = raw_scratch;
    input.body = body_of(view, event);
    instagram_parse_answer(&input, &work->outcome);
    (void)instagram_emit_result(out, &work->outcome.result);
}

void instagram_calls_on_go(void *state, const ev_head *head, const outcall_go *event) {
    instagram_calls *calls = state;
    channels_call_arg arg;
    instagram_call_record *slot;
    uint8_t idx = calls->next_slot;
    if (event->service != INSTAGRAM_SERVICE) return;
    if (idx >= INSTAGRAM_CALLS_MAX) idx = 0;
    memcpy(&arg, event->arg, sizeof arg);
    slot = &calls->rows[idx];
    memset(slot, 0, sizeof *slot);
    slot->go_seq = head->seq;
    slot->start_utc = ev_time_known(head) ? head->time_us / 1000000 : 0;
    slot->call = event->call;
    slot->operation = event->operation;
    slot->step = arg.step <= CHANNELS_STEP_MAX ? arg.step : CHANNELS_STEP_SINGLE;
    slot->ref_bytes = arg.ref_bytes <= INSTAGRAM_CONTAINER_ID_MAX ? arg.ref_bytes : 0;
    if (slot->ref_bytes > 0) memcpy(slot->ref, arg.ref, slot->ref_bytes);
    calls->next_slot = instagram_to_u8((idx + 1u) % INSTAGRAM_CALLS_MAX);
}

void instagram_calls_on_result(void *state, const ev_head *head, const outcall_result *event) {
    instagram_calls *calls = state;
    (void)head;
    for (size_t idx = 0; idx < INSTAGRAM_CALLS_MAX; idx++) {
        if (calls->rows[idx].go_seq == event->go_seq && event->go_seq != 0) {
            calls->rows[idx].answered = 1;
            return;
        }
    }
}

void instagram_calls_on_started(void *state, const ev_head *head, const ev_started *event) {
    instagram_calls *calls = state;
    (void)head;
    (void)event;
    memset(calls->rows, 0, sizeof calls->rows);
    calls->next_slot = 0;
}
