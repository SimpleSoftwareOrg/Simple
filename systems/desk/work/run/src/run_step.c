#include <string.h>

#include "systems/desk/work/run/src/run_glue.h"

static uint16_t run_cstr_len(const char *text, uint16_t limit) {
    uint16_t length = 0;
    while (length < limit && text[length] != '\0') {
        length += 1u;
    }
    return length;
}

static bool run_emit_click_step(const run_step *step, uint16_t site_id, ev_out *out) {
    guest_input_click_wanted event = {0};
    event.pos_x = step->pos_x;
    event.pos_y = step->pos_y;
    event.site_id = site_id;
    event.button = GUEST_BTN_LEFT;
    event.flags = (step->flags & WORK_STEP_FLAG_SUBMIT) != 0u ? GUEST_INPUT_FLAG_SUBMIT : 0u;
    return run_emit_guest_input_click_wanted(out, &event);
}

static bool run_emit_type_step(const run_step *step, ev_out *out) {
    guest_input_type_wanted event = {0};
    uint16_t text_len = run_cstr_len(step->text_ref, WORK_NAME_BYTES);
    unsigned char *tail;
    event.text_bytes = text_len;
    tail = run_emit_guest_input_type_wanted(out, &event, text_len);
    if (tail == NULL) return false;
    if (text_len > 0u) memcpy(tail, step->text_ref, text_len);
    ev_commit(out);
    return true;
}

static bool run_emit_key_step(const run_step *step, uint16_t site_id, ev_out *out) {
    guest_input_key_wanted event = {0};
    event.key_code = step->key_code == 0u ? GUEST_KEY_ENTER : step->key_code;
    event.site_id = site_id;
    event.modifiers = 0;
    event.flags = (step->flags & WORK_STEP_FLAG_SUBMIT) != 0u ? GUEST_INPUT_FLAG_SUBMIT : 0u;
    return run_emit_guest_input_key_wanted(out, &event);
}

bool run_emit_step_input(const run_step *step, uint16_t site_id, uint16_t step_index, ev_out *out) {
    if (step->kind == WORK_STEP_MOVE || step->kind == WORK_STEP_CLICK) {
        return run_emit_click_step(step, site_id, out);
    }
    if (step->kind == WORK_STEP_TYPE || step->kind == WORK_STEP_UPLOAD) {
        return run_emit_type_step(step, out);
    }
    if (step->kind == WORK_STEP_KEY) {
        return run_emit_key_step(step, site_id, out);
    }
    return run_emit_capture_for_step(step_index, out);
}

bool run_emit_input_for_step(const run_state *state, uint16_t step_index, ev_out *out) {
    return run_emit_step_input(&state->steps[step_index], state->active_site_id, step_index, out);
}

bool run_emit_capture_for_step(uint16_t step_index, ev_out *out) {
    guest_screen_wanted event = {0};
    event.step_num = step_index;
    event.short_lived = 0;
    return run_emit_guest_screen_wanted(out, &event);
}

static bool run_emit_step_start_row(ev_out *out, uint32_t run_id, uint16_t step_index,
                                    uint8_t step_kind) {
    work_step_started event = {0};
    event.run_id = run_id;
    event.step_index = step_index;
    event.step_kind = step_kind;
    event.phase = step_kind == WORK_STEP_WAIT ? WORK_PHASE_CAPTURE : WORK_PHASE_ACT;
    event.attempt = 1;
    return run_emit_work_step_started(out, &event);
}

static void run_emit_gate_decision_ctx(const run_stop_ctx *ctx, ev_out *out, uint16_t step_index, uint8_t flags) {
    run_stop_spec spec = {WORK_STEP_RES_SKIPPED, WORK_RESULT_WAITS_PERSON, WORK_STOP_NONE, WORK_NEXT_PERSON};
    if ((flags & WORK_RUN_FLAG_PREPARE_ONLY) != 0u) {
        run_emit_stop_ctx(ctx, out, step_index, spec);
        return;
    }
    if ((flags & WORK_RUN_FLAG_DRY_RUN) != 0u) {
        spec.run_result = WORK_RESULT_DONE;
        spec.next_action = WORK_NEXT_NONE;
        run_emit_stop_ctx(ctx, out, step_index, spec);
        return;
    }
    spec.step_result = WORK_STEP_RES_STOPPED;
    spec.run_result = WORK_RESULT_STOPPED;
    spec.stop_reason = WORK_STOP_SUBMIT_GATE_CLOSED;
    run_emit_stop_ctx(ctx, out, step_index, spec);
}

static void run_emit_gate_decision(const run_state *state, ev_out *out, uint16_t step_index, uint8_t flags) {
    run_stop_ctx ctx = {0};
    ctx.run_id = state->run_id;
    memcpy(ctx.job_id, state->active_job_id, sizeof ctx.job_id);
    memcpy(ctx.pub_id, state->active_pub_id, sizeof ctx.pub_id);
    run_emit_gate_decision_ctx(&ctx, out, step_index, flags);
}

void run_advance_to_step(const run_state *state, uint16_t step_index, ev_out *out) {
    run_stop_spec stop = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_CAP_REACHED, WORK_NEXT_PERSON};
    if (step_index >= state->step_count || step_index >= RUN_MAX_STEPS ||
        state->steps_taken >= run_effective_step_cap(state)) {
        run_emit_stop(state, out, step_index >= state->step_count ? state->step_index : step_index, stop);
        return;
    }
    if (!run_step_kind_ok(state->steps[step_index].kind)) {
        stop.stop_reason = WORK_STOP_UNEXPECTED_SCREEN;
        run_emit_stop(state, out, step_index, stop);
        return;
    }
    if (run_step_is_gate(state, step_index) &&
        ((state->active_flags & WORK_RUN_FLAG_MASK) != 0u || state->gate_open == 0u)) {
        run_emit_gate_decision(state, out, step_index, state->active_flags);
        return;
    }
    (void)run_emit_step_start_row(out, state->run_id, step_index, state->steps[step_index].kind);
    (void)run_emit_input_for_step(state, step_index, out);
}

void run_start_step_after_wanted(const run_state *state, const work_run_started *started, ev_out *out) {
    if (run_step_is_gate(state, 0u)) {
        run_stop_ctx ctx = {0};
        ctx.run_id = started->run_id;
        memcpy(ctx.job_id, started->job_id, sizeof ctx.job_id);
        memcpy(ctx.pub_id, started->pub_id, sizeof ctx.pub_id);
        run_emit_gate_decision_ctx(&ctx, out, 0u, started->flags);
        return;
    }
    (void)run_emit_step_start_row(out, started->run_id, 0u, state->steps[0].kind);
    (void)run_emit_step_input(&state->steps[0], started->site_id, 0u, out);
}

void run_retry_step(const run_state *state, uint32_t attempt, ev_out *out) {
    work_step_started event = {0};
    uint8_t step_kind;
    if (state->step_index >= RUN_MAX_STEPS || !run_step_kind_ok(state->steps[state->step_index].kind)) return;
    step_kind = state->steps[state->step_index].kind;
    event.run_id = state->run_id;
    event.step_index = state->step_index;
    event.step_kind = step_kind;
    event.phase = step_kind == WORK_STEP_WAIT ? WORK_PHASE_CAPTURE : WORK_PHASE_ACT;
    event.attempt = attempt;
    (void)run_emit_work_step_started(out, &event);
    (void)run_emit_input_for_step(state, state->step_index, out);
}
