#include <string.h>

#include "systems/desk/work/run/src/run_glue.h"

void run_emit_stop_ctx(const run_stop_ctx *ctx, ev_out *out, uint16_t step_index, run_stop_spec spec) {
    work_step_ended step_end = {0};
    work_run_ended run_end = {0};
    uint16_t safe_step = step_index > WORK_STEP_INDEX_MAX ? WORK_STEP_INDEX_MAX : step_index;
    step_end.run_id = ctx->run_id;
    step_end.step_index = safe_step;
    step_end.result = spec.step_result;
    step_end.stop_reason = spec.stop_reason;
    (void)run_emit_work_step_ended(out, &step_end);
    memcpy(run_end.job_id, ctx->job_id, sizeof run_end.job_id);
    memcpy(run_end.pub_id, ctx->pub_id, sizeof run_end.pub_id);
    run_end.run_id = ctx->run_id;
    run_end.last_step = safe_step;
    run_end.result = spec.run_result;
    run_end.stop_reason = spec.stop_reason;
    run_end.next_action = spec.next_action;
    (void)run_emit_work_run_ended(out, &run_end);
}

static void run_emit_readback_abort(const run_state *state, ev_out *out, uint16_t step_index, run_stop_spec spec) {
    work_run_ended run_end = {0};
    memcpy(run_end.job_id, state->active_job_id, sizeof run_end.job_id);
    memcpy(run_end.pub_id, state->active_pub_id, sizeof run_end.pub_id);
    run_end.run_id = state->run_id;
    run_end.last_step = step_index > WORK_STEP_INDEX_MAX ? WORK_STEP_INDEX_MAX : step_index;
    run_end.result = WORK_RESULT_UNKNOWN;
    run_end.stop_reason = spec.stop_reason;
    run_end.next_action = spec.next_action;
    (void)run_emit_work_run_ended(out, &run_end);
}

void run_emit_stop(const run_state *state, ev_out *out, uint16_t step_index, run_stop_spec spec) {
    run_stop_ctx ctx = {0};
    if (state->waiting_readback != 0u) {
        run_emit_readback_abort(state, out, step_index, spec);
        return;
    }
    ctx.run_id = state->run_id;
    memcpy(ctx.job_id, state->active_job_id, sizeof ctx.job_id);
    memcpy(ctx.pub_id, state->active_pub_id, sizeof ctx.pub_id);
    run_emit_stop_ctx(&ctx, out, step_index, spec);
}

void run_emit_reject(ev_out *out, uint32_t run_id, uint16_t reason, uint16_t detail) {
    work_rejected event = {0};
    event.run_id = run_id;
    event.reason = reason;
    event.detail = detail;
    (void)run_emit_work_rejected(out, &event);
}

void run_on_playbook(const ev_view *view, const ev_head *head,
                     const work_playbook_loaded *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    uint32_t tail_bytes = 0;
    const unsigned char *tail;
    if (state == NULL) return;
    if (state->active != 0u) {
        run_emit_reject(out, state->run_id, WORK_REJECT_BUSY, 0);
        return;
    }
    tail = ev_view_tail(view, &tail_bytes);
    if (head->len < sizeof *event || !run_playbook_header_ok(event, tail_bytes) ||
        !run_tail_steps_ok(tail, tail_bytes, event->step_count)) {
        run_emit_reject(out, state->run_id, WORK_REJECT_BAD_PLAYBOOK, event->step_count);
    }
}

static uint16_t run_wanted_problem(const run_state *state, const work_run_wanted *event) {
    if (state->active != 0u) return WORK_REJECT_BUSY;
    if ((event->flags & ~WORK_RUN_FLAG_MASK) != 0u) return WORK_REJECT_BAD_FLAGS;
    if (state->has_playbook == 0u) return WORK_REJECT_NO_PLAYBOOK;
    if (memcmp(event->playbook_hash, state->playbook_hash, WORK_HASH_BYTES) != 0) {
        return WORK_REJECT_HASH_MISMATCH;
    }
    if (!run_steps_array_ok(state->steps, state->step_count)) return WORK_REJECT_BAD_PLAYBOOK;
    return 0;
}

static void run_build_started(const run_state *state, const work_run_wanted *event,
                              work_run_started *started) {
    uint32_t base_id = state->run_id >= state->last_run_id ? state->run_id : state->last_run_id;
    memset(started, 0, sizeof *started);
    memcpy(started->job_id, event->job_id, sizeof started->job_id);
    memcpy(started->pub_id, event->pub_id, sizeof started->pub_id);
    memcpy(started->playbook_hash, event->playbook_hash, sizeof started->playbook_hash);
    memcpy(started->content_hash, event->content_hash, sizeof started->content_hash);
    started->run_id = base_id == UINT32_MAX ? 1u : base_id + 1u;
    started->step_count = state->step_count;
    started->site_id = event->site_id;
    started->flags = event->flags;
}

static void run_stop_locked_start(const work_run_started *started, ev_out *out) {
    run_stop_ctx ctx = {0};
    run_stop_spec spec = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_PERSON_AT_CONSOLE, WORK_NEXT_PERSON};
    ctx.run_id = started->run_id;
    memcpy(ctx.job_id, started->job_id, sizeof ctx.job_id);
    memcpy(ctx.pub_id, started->pub_id, sizeof ctx.pub_id);
    run_emit_stop_ctx(&ctx, out, 0u, spec);
}

void run_on_start_allowed(const ev_view *view, const ev_head *head,
                          const work_site_start_allowed *event, ev_out *out) {
    work_run_wanted wanted;
    memcpy(&wanted, event, sizeof wanted);
    run_on_run_wanted(view, head, &wanted, out);
}

void run_on_run_wanted(const ev_view *view, const ev_head *head, const work_run_wanted *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    work_run_started started;
    uint16_t problem;
    (void)head;
    if (state == NULL) return;
    problem = run_wanted_problem(state, event);
    if (problem != 0u) {
        run_emit_reject(out, state->run_id, problem, event->flags);
        return;
    }
    run_build_started(state, event, &started);
    if (!run_emit_work_run_started(out, &started)) return;
    if (state->console_locked != 0u) {
        run_stop_locked_start(&started, out);
        return;
    }
    run_start_step_after_wanted(state, &started, out);
}

static bool run_tick_exceeds_cap(const run_state *state, uint32_t delta) {
    uint32_t step_cap = state->steps[state->step_index].cap_ticks;
    uint32_t next_step = run_add_ticks_sat(state->step_wait_ticks, delta);
    uint32_t next_total = run_add_ticks_sat(state->total_wait_ticks, delta);
    if (step_cap > 0u && next_step >= step_cap) return true;
    return state->wait_budget_ticks > 0u && next_total >= state->wait_budget_ticks;
}

static void run_emit_capture_phase(const run_state *state, ev_out *out) {
    work_step_started started = {0};
    started.run_id = state->run_id;
    started.step_index = state->step_index;
    started.step_kind = state->steps[state->step_index].kind;
    started.phase = WORK_PHASE_CAPTURE;
    started.attempt = state->step_attempts;
    (void)run_emit_work_step_started(out, &started);
    (void)run_emit_capture_for_step(state->step_index, out);
}

static void run_tick_readback_wait(const run_state *state, uint32_t delta, ev_out *out) {
    uint32_t limit = run_readback_wait_limit(state);
    run_stop_spec spec = {WORK_STEP_RES_UNKNOWN, WORK_RESULT_UNKNOWN, WORK_STOP_CAP_REACHED, WORK_NEXT_PERSON};
    if (run_add_ticks_sat(state->step_wait_ticks, delta) >= limit) {
        run_emit_stop(state, out, state->step_index, spec);
    }
}

void run_on_tick(const ev_view *view, const ev_head *head, const work_tick *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    (void)head;
    if (state == NULL || state->active == 0u) return;
    if (state->waiting_readback != 0u) {
        run_tick_readback_wait(state, event->count, out);
        return;
    }
    if (state->step_index >= RUN_MAX_STEPS) return;
    if (run_tick_exceeds_cap(state, event->count)) {
        run_stop_spec spec = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_CAP_REACHED, WORK_NEXT_PERSON};
        run_emit_stop(state, out, state->step_index, spec);
        return;
    }
    if (state->step_phase != WORK_PHASE_ACT) return;
    if (state->step_index >= state->step_count || !run_step_kind_ok(state->steps[state->step_index].kind)) return;
    run_emit_capture_phase(state, out);
}

static bool run_frame_step_ready(const run_state *state) {
    if (state == NULL || state->active == 0u || state->step_phase != WORK_PHASE_CAPTURE) return false;
    if (state->step_index >= state->step_count || state->step_index >= RUN_MAX_STEPS) return false;
    return run_step_kind_ok(state->steps[state->step_index].kind);
}

static void run_emit_check_phase(const run_state *state, const uint8_t frame_hash[WORK_HASH_BYTES], ev_out *out) {
    work_step_started started = {.run_id = state->run_id, .step_index = state->step_index,
                                 .step_kind = state->steps[state->step_index].kind,
                                 .phase = WORK_PHASE_CHECK, .attempt = state->step_attempts};
    work_verify_asked asked = {0};
    (void)run_emit_work_step_started(out, &started);
    if ((state->steps[state->step_index].flags & WORK_STEP_FLAG_PREVIEW) != 0u &&
        run_emit_typed_for_preview(state, out)) return;
    memcpy(asked.frame_hash, frame_hash, sizeof asked.frame_hash);
    asked.run_id = state->run_id;
    asked.step_index = state->step_index;
    asked.question_code = run_step_question(&state->steps[state->step_index]);
    (void)run_emit_work_verify_asked(out, &asked);
}

void run_on_screen_frame(const ev_view *view, const ev_head *head,
                         const work_guest_screen_frame *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    (void)head;
    if (!run_frame_step_ready(state)) return;
    run_emit_check_phase(state, event->hash, out);
}

static uint8_t run_stop_for_qid(uint8_t qid) {
    if (qid == WORK_QID_SESSION_ALIVE) return WORK_STOP_LANDMARK_FAILED;
    if (qid == WORK_QID_PREVIEW_MATCHES) return WORK_STOP_PREVIEW_DIFFERS;
    if (qid == WORK_QID_SUBMIT_READY) return WORK_STOP_SUBMIT_GATE_CLOSED;
    return WORK_STOP_UNEXPECTED_SCREEN;
}

static void run_handle_verify_negative(const run_state *state, uint8_t answer_code, ev_out *out) {
    const run_step *step = &state->steps[state->step_index];
    uint8_t qid = run_step_question(step);
    run_stop_spec spec = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_UNEXPECTED_SCREEN, WORK_NEXT_PERSON};
    if (qid == WORK_QID_SCREEN_MATCHES && answer_code == WORK_VERIFY_NO && step->max_repeats > 1u &&
        run_step_kind_ok(step->kind)) {
        if (state->step_attempts < step->max_repeats) {
            run_retry_step(state, state->step_attempts + 1u, out);
            return;
        }
        spec.stop_reason = WORK_STOP_CAP_REACHED;
        run_emit_stop(state, out, state->step_index, spec);
        return;
    }
    spec.stop_reason = run_stop_for_qid(qid);
    run_emit_stop(state, out, state->step_index, spec);
}

static bool run_answer_matches_active(const run_state *state, const work_verify_answered *event) {
    if (state->active == 0u || state->step_phase != WORK_PHASE_CHECK) return false;
    if (state->step_index >= state->step_count || state->step_index >= RUN_MAX_STEPS) return false;
    return event->run_id == state->run_id && event->step_index == state->step_index;
}

static bool run_answer_is_unavailable(uint8_t answer_code) {
    return answer_code == WORK_VERIFY_UNAVAILABLE || answer_code == WORK_VERIFY_BAD_REPLY ||
           answer_code == 0u || answer_code > WORK_VERIFY_MAX;
}

static bool run_answer_is_negative(uint8_t answer_code) {
    return answer_code == WORK_VERIFY_NO || answer_code == WORK_VERIFY_ABSENT ||
           answer_code == WORK_VERIFY_AMBIGUOUS;
}

static void run_handle_verify_positive(const run_state *state, ev_out *out) {
    work_step_ended step_end = {.run_id = state->run_id, .step_index = state->step_index,
                                .result = WORK_STEP_RES_OK, .stop_reason = WORK_STOP_NONE};
    work_run_ended run_end = {.run_id = state->run_id, .last_step = state->step_index,
                              .result = WORK_RESULT_DONE, .stop_reason = WORK_STOP_NONE,
                              .next_action = WORK_NEXT_NONE};
    uint16_t next_step = state->step_index;
    (void)run_emit_work_step_ended(out, &step_end);
    if ((uint32_t)state->step_index + 1u >= state->step_count) {
        if ((state->steps[state->step_index].flags & WORK_STEP_FLAG_SUBMIT) != 0u) return;
        memcpy(run_end.job_id, state->active_job_id, sizeof run_end.job_id);
        memcpy(run_end.pub_id, state->active_pub_id, sizeof run_end.pub_id);
        (void)run_emit_work_run_ended(out, &run_end);
        return;
    }
    next_step += 1u;
    run_advance_to_step(state, next_step, out);
}

void run_on_verify_replied(const ev_view *view, const ev_head *head,
                           const work_verify_replied *event, ev_out *out) {
    work_verify_answered answered = {0};
    if (event->question_kind != WORK_QKIND_STEP) return;
    memcpy(answered.frame_hash, event->frame_hash, sizeof answered.frame_hash);
    answered.run_id = event->run_id;
    answered.step_index = event->step_index;
    answered.point_x = event->point_x;
    answered.point_y = event->point_y;
    answered.question_code = event->question_code;
    answered.answer_code = event->answer_code;
    run_on_verify_answered(view, head, &answered, out);
}

static void run_emit_preview_stop(const run_state *state, const work_preview_ended *event, ev_out *out) {
    work_run_stop_detail detail = {0};
    run_stop_spec spec = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_PREVIEW_DIFFERS, WORK_NEXT_PERSON};
    uint16_t field_idx = event->fields_checked;
    if (event->stop_reason >= 1u && event->stop_reason <= WORK_STOP_MAX) spec.stop_reason = event->stop_reason;
    if (field_idx > 0u) field_idx -= 1u;
    detail.run_id = state->run_id;
    detail.step_index = state->step_index <= WORK_STEP_INDEX_MAX ? state->step_index : 0u;
    detail.detail = field_idx;
    detail.stop_reason = spec.stop_reason;
    (void)run_emit_work_run_stop_detail(out, &detail);
    run_emit_stop(state, out, state->step_index, spec);
}

void run_on_preview_ended(const ev_view *view, const ev_head *head,
                          const work_preview_ended *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    (void)head;
    if (state == NULL || state->active == 0u || event->run_id != state->run_id) return;
    if (state->step_phase != WORK_PHASE_CHECK || event->step_index != state->step_index) return;
    if (event->passed != 0u) {
        run_handle_verify_positive(state, out);
        return;
    }
    run_emit_preview_stop(state, event, out);
}

void run_on_readback_ended(const ev_view *view, const ev_head *head,
                           const work_readback_ended *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    work_run_ended run_end = {0};
    (void)head;
    if (state == NULL || state->active == 0u || state->waiting_readback == 0u) return;
    if (event->run_id != state->run_id) return;
    memcpy(run_end.job_id, state->active_job_id, sizeof run_end.job_id);
    memcpy(run_end.pub_id, state->active_pub_id, sizeof run_end.pub_id);
    run_end.run_id = state->run_id;
    run_end.last_step = state->step_index <= WORK_STEP_INDEX_MAX ? state->step_index : 0u;
    if (event->result == WORK_RB_RES_LIVE) {
        run_end.result = WORK_RESULT_DONE;
    } else {
        run_end.result = WORK_RESULT_UNKNOWN;
        run_end.stop_reason = event->stop_reason <= WORK_STOP_MAX ? event->stop_reason : WORK_STOP_NONE;
        run_end.next_action = event->next_action <= WORK_NEXT_MAX ? event->next_action : WORK_NEXT_PERSON;
    }
    (void)run_emit_work_run_ended(out, &run_end);
}

void run_on_verify_answered(const ev_view *view, const ev_head *head,
                            const work_verify_answered *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    run_stop_spec spec = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_VERIFIER_UNAVAILABLE, WORK_NEXT_PERSON};
    (void)head;
    if (state == NULL) return;
    if (!run_answer_matches_active(state, event)) {
        run_emit_reject(out, state->run_id, WORK_REJECT_BAD_ANSWER, event->answer_code);
        return;
    }
    if (run_answer_is_unavailable(event->answer_code)) {
        run_emit_stop(state, out, state->step_index, spec);
        return;
    }
    if (run_answer_is_negative(event->answer_code)) {
        run_handle_verify_negative(state, event->answer_code, out);
        return;
    }
    run_handle_verify_positive(state, out);
}

void run_on_console_locked(const ev_view *view, const ev_head *head,
                           const work_guest_console_locked *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    run_stop_spec spec = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_PERSON_AT_CONSOLE, WORK_NEXT_PERSON};
    (void)head;
    (void)event;
    if (state == NULL || state->active == 0u) return;
    run_emit_stop(state, out, state->step_index, spec);
}

void run_on_input_refused(const ev_view *view, const ev_head *head,
                          const work_guest_input_refused *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    run_stop_spec spec = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_UNEXPECTED_SCREEN, WORK_NEXT_PERSON};
    (void)head;
    if (state == NULL || state->active == 0u) return;
    if (event->reason >= GUEST_REFUSE_CAP_ACTIONS && event->reason <= GUEST_REFUSE_CAP_SITES) {
        spec.stop_reason = WORK_STOP_CAP_REACHED;
    }
    run_emit_stop(state, out, state->step_index, spec);
}

void run_on_screen_refused(const ev_view *view, const ev_head *head,
                           const work_guest_screen_refused *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    run_stop_spec spec = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_UNEXPECTED_SCREEN, WORK_NEXT_PERSON};
    (void)head;
    if (state == NULL || state->active == 0u) return;
    if (event->reason == GUEST_SCREEN_REFUSE_LOCKED) spec.stop_reason = WORK_STOP_PERSON_AT_CONSOLE;
    run_emit_stop(state, out, state->step_index, spec);
}

void run_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    run_stop_spec spec = {WORK_STEP_RES_UNKNOWN, WORK_RESULT_UNKNOWN, WORK_STOP_NONE, WORK_NEXT_READBACK};
    (void)head;
    (void)event;
    if (state == NULL || state->active == 0u) return;
    run_emit_stop(state, out, state->step_index, spec);
}

uint32_t run_pack_playbook(const work_playbook_loaded *header, const run_step *steps,
                           unsigned char *buffer, uint32_t buffer_bytes) {
    uint32_t tail_bytes;
    uint32_t total;
    if (header == NULL || buffer == NULL || header->step_count == 0u || header->step_count > RUN_MAX_STEPS) {
        return 0;
    }
    if (header->gate_step >= header->step_count || !run_steps_array_ok(steps, header->step_count)) return 0;
    tail_bytes = (uint32_t)header->step_count * WORK_STEP_BYTES;
    total = WORK_PLAYBOOK_LOADED_BYTES + tail_bytes;
    if (total > buffer_bytes) return 0;
    memcpy(buffer, header, WORK_PLAYBOOK_LOADED_BYTES);
    memcpy(buffer + WORK_PLAYBOOK_LOADED_BYTES, steps, tail_bytes);
    return total;
}

bool run_load_playbook(run_state *state, const work_playbook_loaded *header, const run_step *steps,
                       uint32_t step_count) {
    uint32_t index;
    if (state == NULL || header == NULL || state->active != 0u) return false;
    if (step_count == 0u || step_count > RUN_MAX_STEPS || step_count != header->step_count) return false;
    if (header->gate_step >= header->step_count || !run_steps_array_ok(steps, header->step_count)) return false;
    memcpy(state->playbook_hash, header->playbook_hash, sizeof state->playbook_hash);
    state->wait_budget_ticks = header->wait_budget_ticks;
    state->step_cap = header->step_cap;
    state->step_count = header->step_count;
    state->gate_step = header->gate_step;
    for (index = 0; index < step_count; index++) {
        state->steps[index] = steps[index];
    }
    state->has_playbook = 1;
    return true;
}

bool run_is_active(const run_state *state) {
    return state != NULL && state->active != 0u;
}

uint32_t run_active_id(const run_state *state) {
    return state == NULL || state->active == 0u ? 0u : state->run_id;
}

uint16_t run_current_step(const run_state *state) {
    return state == NULL ? 0u : state->step_index;
}

uint8_t run_current_phase(const run_state *state) {
    return state == NULL ? 0u : state->step_phase;
}

uint8_t run_current_state(const run_state *state) {
    return state == NULL ? RUN_STATE_IDLE : state->run_phase;
}

uint8_t run_last_result(const run_state *state) {
    return state == NULL ? WORK_RESULT_NONE : state->last_result;
}

uint8_t run_last_stop_reason(const run_state *state) {
    return state == NULL ? WORK_STOP_NONE : state->last_stop_reason;
}

uint16_t run_last_stop_detail(const run_state *state) {
    return state == NULL ? 0u : state->last_stop_detail;
}

uint8_t run_last_next_action(const run_state *state) {
    return state == NULL ? WORK_NEXT_NONE : state->last_next_action;
}

bool run_waiting_readback(const run_state *state) {
    return state != NULL && state->waiting_readback != 0u;
}

bool run_gate_is_open(const run_state *state) {
    return state != NULL && state->gate_open != 0u;
}

bool run_console_is_locked(const run_state *state) {
    return state != NULL && state->console_locked != 0u;
}

uint32_t run_step_attempts(const run_state *state) {
    return state == NULL ? 0u : state->step_attempts;
}

uint32_t run_steps_taken(const run_state *state) {
    return state == NULL ? 0u : state->steps_taken;
}

uint32_t run_step_wait_ticks(const run_state *state) {
    return state == NULL ? 0u : state->step_wait_ticks;
}

uint32_t run_total_wait_ticks(const run_state *state) {
    return state == NULL ? 0u : state->total_wait_ticks;
}
