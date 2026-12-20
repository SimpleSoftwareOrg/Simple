#include <string.h>

#include "systems/desk/work/verify/src/verify_glue.h"

bool verify_step_in_mask(uint64_t mask, uint16_t step_index) {
    if (step_index > WORK_STEP_INDEX_MAX) return false;
    return (mask & (UINT64_C(1) << step_index)) != 0u;
}

bool verify_hash_equal(const uint8_t first[WORK_HASH_BYTES], const uint8_t second[WORK_HASH_BYTES]) {
    return memcmp(first, second, WORK_HASH_BYTES) == 0;
}

uint32_t verify_add_ticks_sat(uint32_t base, uint32_t delta) {
    if (UINT32_MAX - base < delta) return UINT32_MAX;
    return base + delta;
}

void verify_emit_reject(ev_out *out, uint32_t run_id, uint16_t reason, uint16_t detail) {
    work_rejected event = {0};
    event.run_id = run_id;
    event.reason = reason;
    event.detail = detail;
    (void)verify_emit_rejected(out, &event);
}

static void verify_emit_gate_flag(const verify_state *state, ev_out *out, verify_gate_spec spec) {
    uint16_t step_idx = state->gate_step <= WORK_STEP_INDEX_MAX ? state->gate_step : 0u;
    if (spec.open != 0u) {
        work_gate_opened opened = {0};
        memcpy(opened.job_id, state->active_job_id, sizeof opened.job_id);
        memcpy(opened.pub_id, state->active_pub_id, sizeof opened.pub_id);
        opened.run_id = state->run_id;
        opened.step_index = step_idx;
        (void)verify_emit_gate_opened(out, &opened);
        return;
    }
    work_gate_refused refused = {0};
    memcpy(refused.job_id, state->active_job_id, sizeof refused.job_id);
    memcpy(refused.pub_id, state->active_pub_id, sizeof refused.pub_id);
    refused.run_id = state->run_id;
    refused.step_index = step_idx;
    refused.reason = spec.refuse_code;
    (void)verify_emit_gate_refused(out, &refused);
}

void verify_emit_gate_decision(const verify_state *state, ev_out *out, verify_gate_spec spec) {
    work_gate_result detail = {0};
    uint16_t step_idx = state->gate_step <= WORK_STEP_INDEX_MAX ? state->gate_step : 0u;
    verify_emit_gate_flag(state, out, spec);
    memcpy(detail.job_id, state->active_job_id, sizeof detail.job_id);
    memcpy(detail.pub_id, state->active_pub_id, sizeof detail.pub_id);
    memcpy(detail.frame_hash, state->last_frame_hash, sizeof detail.frame_hash);
    detail.run_id = state->run_id;
    detail.step_index = step_idx;
    detail.result = spec.result;
    detail.refuse_reason = spec.sub_reason;
    detail.next_action = spec.next_action;
    (void)verify_emit_gate_result(out, &detail);
}

void verify_close_gate(const verify_state *state, ev_out *out, uint8_t refuse_code) {
    verify_gate_spec spec = {0, refuse_code, WORK_GATE_RES_REFUSED, refuse_code, WORK_NEXT_NONE};
    if (refuse_code == WORK_GATE_REFUSE_LOCKED) spec.next_action = WORK_NEXT_PERSON;
    verify_emit_gate_decision(state, out, spec);
}

static verify_gate_spec verify_choose_mode_spec(uint8_t run_flags) {
    verify_gate_spec spec = {0, WORK_GATE_REFUSE_NOT_READY, WORK_GATE_RES_WAITS_PERSON,
                             WORK_GATE_SUB_PREPARE_ONLY, WORK_NEXT_PERSON};
    if ((run_flags & WORK_RUN_FLAG_PREPARE_ONLY) != 0u) return spec;
    if ((run_flags & WORK_RUN_FLAG_DRY_RUN) != 0u) {
        spec.result = WORK_GATE_RES_DONE_DRY;
        spec.sub_reason = WORK_GATE_SUB_DRY_RUN;
        spec.next_action = WORK_NEXT_NONE;
        return spec;
    }
    spec.open = 1u;
    spec.refuse_code = 0u;
    spec.result = WORK_GATE_RES_OPENED;
    spec.sub_reason = WORK_GATE_SUB_NONE;
    spec.next_action = WORK_NEXT_NONE;
    return spec;
}

static verify_gate_spec verify_choose_cond_spec(const verify_state *state, bool preview_ok_now, bool lock_now) {
    verify_gate_spec spec = {0, WORK_GATE_REFUSE_PREVIEW, WORK_GATE_RES_REFUSED,
                             WORK_GATE_SUB_PREVIEW, WORK_NEXT_NONE};
    if (!preview_ok_now && state->preview_passed == 0u) return spec;
    if (lock_now || state->lock_since_preview != 0u || state->console_locked != 0u) {
        spec.refuse_code = WORK_GATE_REFUSE_LOCKED;
        spec.sub_reason = WORK_GATE_SUB_LOCKED;
        spec.next_action = WORK_NEXT_PERSON;
        return spec;
    }
    if (state->has_typed_hash == 0u || !verify_hash_equal(state->content_hash, state->typed_content_hash)) {
        spec.refuse_code = WORK_GATE_REFUSE_APPROVAL;
        spec.sub_reason = WORK_GATE_SUB_APPROVAL;
        return spec;
    }
    return verify_choose_mode_spec(state->run_flags);
}

static verify_gate_spec verify_choose_gate_spec(const verify_state *state, bool preview_ok_now, bool lock_now) {
    verify_gate_spec spec = {0, WORK_GATE_REFUSE_NOT_READY, WORK_GATE_RES_REFUSED,
                             WORK_GATE_SUB_NOT_READY, WORK_NEXT_NONE};
    if (state->gate_opened_once != 0u || state->gate_used != 0u) return spec;
    return verify_choose_cond_spec(state, preview_ok_now, lock_now);
}

void verify_evaluate_gate(const verify_state *state, ev_out *out, bool preview_ok_now, bool lock_now) {
    verify_gate_spec spec = verify_choose_gate_spec(state, preview_ok_now, lock_now);
    verify_emit_gate_decision(state, out, spec);
}

void verify_on_readback_loaded(const ev_view *view, const ev_head *head, const work_readback_loaded *event,
                               ev_out *out) {
    const verify_state *state = verify_read_state(view);
    uint32_t tail_bytes = 0;
    const unsigned char *tail;
    if (state == NULL) return;
    tail = ev_view_tail(view, &tail_bytes);
    if (head->len < sizeof *event || !verify_readback_header_ok(event, tail_bytes) ||
        !verify_readback_tail_ok(tail, tail_bytes, event->step_count)) {
        verify_emit_reject(out, state->run_id, WORK_REJECT_BAD_PLAYBOOK, event->step_count);
    }
}

static bool verify_preview_args_ok(const verify_state *state, const ev_head *head,
                                   const work_preview_fields *event, ev_bytes tail) {
    if (head->len < sizeof *event || state->gate_used != 0u) return false;
    if (!verify_preview_header_ok(event, tail.len)) return false;
    if (!verify_preview_tail_ok(tail.bytes, tail.len, event->field_count)) return false;
    return state->has_playbook == 0u || event->step_index < state->step_count;
}

void verify_on_preview_fields(const ev_view *view, const ev_head *head, const work_preview_fields *event,
                              ev_out *out) {
    const verify_state *state = verify_read_state(view);
    ev_bytes tail = {0};
    if (state == NULL) return;
    if (state->active == 0u || event->run_id != state->run_id) {
        verify_emit_reject(out, state->run_id, WORK_REJECT_NO_RUN, event->step_index);
        return;
    }
    if (state->preview_phase == VERIFY_PV_ASKING) {
        verify_emit_reject(out, state->run_id, WORK_REJECT_BUSY, event->step_index);
        return;
    }
    tail.bytes = ev_view_tail(view, &tail.len);
    if (!verify_preview_args_ok(state, head, event, tail)) {
        verify_emit_reject(out, state->run_id, WORK_REJECT_BAD_STEP, event->step_index);
        return;
    }
    verify_preview_start(state, event, tail.bytes, out);
}

static void verify_copy_replied(const work_verify_replied *event, work_verify_answered *answered) {
    memset(answered, 0, sizeof *answered);
    memcpy(answered->frame_hash, event->frame_hash, sizeof answered->frame_hash);
    answered->run_id = event->run_id;
    answered->step_index = event->step_index;
    answered->point_x = event->point_x;
    answered->point_y = event->point_y;
    answered->question_code = event->question_code;
    answered->answer_code = event->answer_code;
}

void verify_on_verify_replied(const ev_view *view, const ev_head *head, const work_verify_replied *event,
                              ev_out *out) {
    const verify_state *state = verify_read_state(view);
    work_verify_answered answered;
    (void)head;
    if (state == NULL || event->question_kind == WORK_QKIND_STEP) return;
    verify_copy_replied(event, &answered);
    if (event->question_kind == WORK_QKIND_PREVIEW && state->preview_phase == VERIFY_PV_ASKING &&
        state->active != 0u && event->run_id == state->run_id) {
        verify_preview_answer(state, &answered, out);
        return;
    }
    if (event->question_kind == WORK_QKIND_READBACK && state->readback_phase == VERIFY_RB_WAIT_VERIFY &&
        event->run_id == state->readback_run_id) {
        verify_readback_answer(state, &answered, out);
        return;
    }
    verify_emit_reject(out, state->run_id, WORK_REJECT_BAD_ANSWER, event->question_kind);
}

void verify_on_verify_answered(const ev_view *view, const ev_head *head, const work_verify_answered *event,
                               ev_out *out) {
    const verify_state *state = verify_read_state(view);
    (void)head;
    if (state == NULL) return;
    if (state->preview_phase == VERIFY_PV_ASKING && state->active != 0u && event->run_id == state->run_id) {
        verify_preview_answer(state, event, out);
        return;
    }
    if (state->readback_phase == VERIFY_RB_WAIT_VERIFY && event->run_id == state->readback_run_id) {
        verify_readback_answer(state, event, out);
        return;
    }
    verify_emit_reject(out, state->run_id, WORK_REJECT_BAD_ANSWER, event->answer_code);
}

void verify_on_step_started(const ev_view *view, const ev_head *head, const work_step_started *event, ev_out *out) {
    const verify_state *state = verify_read_state(view);
    (void)head;
    if (state == NULL || state->active == 0u || event->run_id != state->run_id) return;
    if (event->phase == WORK_PHASE_ACT && verify_step_in_mask(state->submit_mask, event->step_index)) {
        if (state->gate_open != 0u) verify_close_gate(state, out, WORK_GATE_REFUSE_NOT_READY);
    }
}

static bool verify_step_end_triggers_readback(const verify_state *state, const work_step_ended *event) {
    if (!verify_step_in_mask(state->submit_mask, event->step_index)) return false;
    return event->result == WORK_STEP_RES_OK || event->result == WORK_STEP_RES_UNKNOWN;
}

static bool verify_step_end_triggers_gate(const verify_state *state, const work_step_ended *event) {
    if (state->active == 0u || state->gate_decided != 0u || event->result != WORK_STEP_RES_OK) return false;
    return state->has_playbook != 0u && (uint32_t)event->step_index + 1u == state->gate_step;
}

void verify_on_step_ended(const ev_view *view, const ev_head *head, const work_step_ended *event, ev_out *out) {
    const verify_state *state = verify_read_state(view);
    (void)head;
    if (state == NULL || event->run_id != state->run_id) return;
    if (verify_step_end_triggers_readback(state, event)) {
        verify_readback_begin_ex(state, out, WORK_RB_TRIGGER_SUBMIT, false);
        return;
    }
    if (verify_step_end_triggers_gate(state, event)) {
        verify_evaluate_gate(state, out, false, false);
    }
}

void verify_on_run_ended(const ev_view *view, const ev_head *head, const work_run_ended *event, ev_out *out) {
    const verify_state *state = verify_read_state(view);
    (void)head;
    if (state == NULL || event->run_id != state->run_id) return;
    if (state->gate_open != 0u) verify_close_gate(state, out, WORK_GATE_REFUSE_NOT_READY);
    if (event->result == WORK_RESULT_UNKNOWN || event->next_action == WORK_NEXT_READBACK) {
        verify_readback_begin_ex(state, out, WORK_RB_TRIGGER_UNKNOWN, false);
    }
}

void verify_on_tick(const ev_view *view, const ev_head *head, const work_tick *event, ev_out *out) {
    const verify_state *state = verify_read_state(view);
    (void)head;
    if (state == NULL) return;
    verify_readback_on_tick(state, event, out);
}

void verify_on_screen_frame(const ev_view *view, const ev_head *head, const work_guest_screen_frame *event, ev_out *out) {
    const verify_state *state = verify_read_state(view);
    (void)head;
    if (state == NULL) return;
    verify_readback_on_frame(state, event, out);
}

void verify_on_readback_address(const ev_view *view, const ev_head *head, const work_readback_address *event,
                                ev_out *out) {
    const verify_state *state = verify_read_state(view);
    uint32_t tail_bytes = 0;
    (void)ev_view_tail(view, &tail_bytes);
    if (state == NULL) return;
    if (head->len < sizeof *event || event->url_bytes > WORK_READBACK_URL_MAX || tail_bytes != event->url_bytes) {
        verify_emit_reject(out, state->readback_run_id, WORK_REJECT_BAD_STEP, event->url_bytes);
    }
}

void verify_on_console_locked(const ev_view *view, const ev_head *head, const work_guest_console_locked *event,
                              ev_out *out) {
    const verify_state *state = verify_read_state(view);
    (void)head;
    (void)event;
    if (state == NULL) return;
    if (state->gate_open != 0u) verify_close_gate(state, out, WORK_GATE_REFUSE_LOCKED);
    if (state->readback_phase >= VERIFY_RB_WALKING && state->readback_phase <= VERIFY_RB_WAIT_RETRY) {
        verify_rb_end_spec spec = {WORK_RB_RES_UNKNOWN, WORK_NEXT_PERSON, WORK_STOP_PERSON_AT_CONSOLE,
                                   state->readback_tries};
        verify_readback_emit_end(state, out, spec, state->last_frame_hash);
    }
}

static void verify_restart_readback(const verify_state *state, ev_out *out) {
    verify_rb_end_spec spec = {WORK_RB_RES_UNKNOWN, WORK_NEXT_PERSON, WORK_STOP_NONE, state->readback_tries};
    uint16_t max_tries = verify_effective_max_tries(state->readback_max_tries);
    if (state->has_readback != 0u && state->readback_step_count > 0u && state->readback_tries < max_tries) {
        work_readback_started started = {0};
        memcpy(started.job_id, state->readback_job_id, sizeof started.job_id);
        memcpy(started.pub_id, state->readback_pub_id, sizeof started.pub_id);
        started.run_id = state->readback_run_id;
        started.try_index = state->readback_tries;
        started.try_index += 1u;
        started.max_tries = max_tries;
        started.trigger = WORK_RB_TRIGGER_UNKNOWN;
        (void)verify_emit_readback_started(out, &started);
        (void)verify_readback_emit_step(state, 0u, out);
        return;
    }
    verify_readback_emit_end(state, out, spec, state->last_frame_hash);
}

void verify_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const verify_state *state = verify_read_state(view);
    (void)head;
    (void)event;
    if (state == NULL) return;
    if (state->gate_open != 0u) verify_close_gate(state, out, WORK_GATE_REFUSE_NOT_READY);
    if (state->readback_phase >= VERIFY_RB_WALKING && state->readback_phase <= VERIFY_RB_WAIT_RETRY) {
        verify_restart_readback(state, out);
        return;
    }
    if (state->active != 0u && state->readback_started_for_run == 0u && state->has_readback == 0u) {
        verify_readback_begin_ex(state, out, WORK_RB_TRIGGER_UNKNOWN, true);
    }
}

bool verify_is_active(const verify_state *state) {
    return state != NULL && state->active != 0u;
}

uint32_t verify_active_run_id(const verify_state *state) {
    return state == NULL ? 0u : state->run_id;
}

uint8_t verify_gate_state(const verify_state *state) {
    return state == NULL ? VERIFY_GATE_CLOSED : state->gate_state;
}

uint8_t verify_gate_refuse_reason(const verify_state *state) {
    return state == NULL ? 0u : state->gate_refuse_reason;
}

bool verify_gate_opened_once(const verify_state *state) {
    return state != NULL && state->gate_opened_once != 0u;
}

bool verify_gate_is_open(const verify_state *state) {
    return state != NULL && state->gate_open != 0u;
}

uint8_t verify_preview_state(const verify_state *state) {
    return state == NULL ? VERIFY_PV_NONE : state->preview_phase;
}

uint16_t verify_preview_field_count(const verify_state *state) {
    return state == NULL ? 0u : state->preview_field_count;
}

uint8_t verify_preview_field_result(const verify_state *state, uint8_t field_code) {
    if (state == NULL || field_code == 0u || field_code > WORK_FIELD_MAX) return 0u;
    return state->preview_results[field_code];
}

uint8_t verify_preview_failed_field(const verify_state *state) {
    return state == NULL ? 0u : state->preview_failed_field;
}

uint8_t verify_readback_state(const verify_state *state) {
    return state == NULL ? VERIFY_RB_IDLE : state->readback_phase;
}

uint16_t verify_readback_tries(const verify_state *state) {
    return state == NULL ? 0u : state->readback_tries;
}

uint16_t verify_readback_max_tries(const verify_state *state) {
    return state == NULL ? 0u : verify_effective_max_tries(state->readback_max_tries);
}

uint16_t verify_readback_spacing_ticks(const verify_state *state) {
    return state == NULL ? 0u : verify_effective_spacing(state->readback_spacing_ticks);
}

uint16_t verify_readback_step(const verify_state *state) {
    return state == NULL ? 0u : state->readback_step_index;
}

uint8_t verify_readback_result(const verify_state *state) {
    return state == NULL ? 0u : state->readback_result;
}

uint16_t verify_readback_url_len(const verify_state *state) {
    return state == NULL ? 0u : state->readback_url_len;
}

const char *verify_readback_url(const verify_state *state) {
    return state == NULL ? "" : state->readback_url;
}

bool verify_console_locked_since_preview(const verify_state *state) {
    return state != NULL && state->lock_since_preview != 0u;
}

bool verify_has_typed_hash(const verify_state *state) {
    return state != NULL && state->has_typed_hash != 0u;
}

bool verify_has_typed_fields(const verify_state *state) {
    return state != NULL && state->has_typed_fields != 0u;
}
