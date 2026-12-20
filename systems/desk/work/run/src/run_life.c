#include <string.h>

#include "systems/desk/work/run/src/run_glue.h"

uint32_t run_verify_timeout_limit(const run_state *state) {
    if (state == NULL || state->verify_timeout_set == 0u) return WORK_VERIFY_TIMEOUT_DEFAULT_TICKS;
    if (state->verify_timeout_ticks < WORK_VERIFY_TIMEOUT_MIN_TICKS ||
        state->verify_timeout_ticks > WORK_VERIFY_TIMEOUT_MAX_TICKS) {
        return WORK_VERIFY_TIMEOUT_DEFAULT_TICKS;
    }
    return state->verify_timeout_ticks;
}

uint32_t run_verify_wait_ticks(const run_state *state) {
    return state == NULL ? 0u : state->verify_wait_ticks;
}

bool run_monitor_is_down(const run_state *state) {
    return state != NULL && state->monitor_down != 0u;
}

bool run_input_is_done(const run_state *state) {
    return state != NULL && state->input_done != 0u;
}

static uint32_t run_clock_delta(uint8_t fresh, uint32_t missed) {
    if (fresh != 0u) return 1u;
    return missed == UINT32_MAX ? UINT32_MAX : missed + 1u;
}

void run_wake_after_step(const run_state *state, ev_out *out) {
    clockwake_need need = {.seconds = 1u, .data_time = false};
    (void)clockwake_after_step(out, RUN_SLOT_CLOCK_WAKE, need, state->wake_s);
}

void run_stop_monitor_down_start(const work_run_started *started, ev_out *out) {
    run_stop_ctx ctx = {0};
    run_stop_spec spec = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_MONITOR_DOWN, WORK_NEXT_PERSON};
    ctx.run_id = started->run_id;
    memcpy(ctx.job_id, started->job_id, sizeof ctx.job_id);
    memcpy(ctx.pub_id, started->pub_id, sizeof ctx.pub_id);
    run_emit_stop_ctx(&ctx, out, 0u, spec);
}

void run_on_input_done(const ev_view *view, const ev_head *head, const work_guest_input_done *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    work_step_started started = {0};
    (void)head;
    (void)event;
    if (state == NULL || state->active == 0u || state->console_locked != 0u) return;
    if (state->step_phase != WORK_PHASE_ACT || state->step_index >= state->step_count) return;
    if (state->step_index >= RUN_MAX_STEPS || !run_step_kind_ok(state->steps[state->step_index].kind)) return;
    started.run_id = state->run_id;
    started.step_index = state->step_index;
    started.step_kind = state->steps[state->step_index].kind;
    started.phase = WORK_PHASE_CAPTURE;
    started.attempt = state->step_attempts;
    (void)run_emit_work_step_started(out, &started);
    (void)run_emit_capture_for_step(state->step_index, out);
    run_wake_after_step(state, out);
}

void run_on_monitor_down(const ev_view *view, const ev_head *head, const work_guest_monitor_down *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    run_stop_spec spec = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_MONITOR_DOWN, WORK_NEXT_PERSON};
    (void)head;
    (void)event;
    if (state == NULL || state->active == 0u) return;
    run_emit_stop(state, out, state->step_index, spec);
}

void run_on_vm_event(const ev_view *view, const ev_head *head, const work_guest_vm_event *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    run_stop_spec spec = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_VM_GONE, WORK_NEXT_PERSON};
    (void)head;
    if (state == NULL || state->active == 0u) return;
    if (event->kind < GUEST_VM_STOP || event->kind > GUEST_VM_MAX) return;
    run_emit_stop(state, out, state->step_index, spec);
}

void run_on_verify_timeout_set(const ev_view *view, const ev_head *head, const work_verify_timeout_set *event,
                               ev_out *out) {
    const run_state *state = run_read_state(view);
    (void)head;
    if (state == NULL) return;
    if (event->timeout_ticks < WORK_VERIFY_TIMEOUT_MIN_TICKS ||
        event->timeout_ticks > WORK_VERIFY_TIMEOUT_MAX_TICKS) {
        run_emit_reject(out, state->run_id, WORK_REJECT_BAD_STEP, 0u);
    }
}

static bool run_check_tick_stops(const run_state *state, uint32_t step_delta, uint32_t verify_delta, ev_out *out) {
    if (state->waiting_readback != 0u) {
        run_tick_readback_wait(state, step_delta, out);
        return true;
    }
    if (state->step_index >= RUN_MAX_STEPS) return true;
    if (state->verify_asked_pending != 0u &&
        run_add_ticks_sat(state->verify_wait_ticks, verify_delta) >= run_verify_timeout_limit(state)) {
        run_stop_spec spec = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED,
                              WORK_STOP_VERIFIER_UNAVAILABLE, WORK_NEXT_PERSON};
        run_emit_stop(state, out, state->step_index, spec);
        return true;
    }
    if (run_tick_exceeds_cap(state, step_delta)) {
        run_stop_spec spec = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_CAP_REACHED, WORK_NEXT_PERSON};
        run_emit_stop(state, out, state->step_index, spec);
        return true;
    }
    return false;
}

void run_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    uint32_t step_delta;
    uint32_t verify_delta;
    clockwake_need need = {.seconds = 1u, .data_time = false};
    (void)head;
    if (state == NULL || state->active == 0u) return;
    step_delta = run_clock_delta(state->step_wait_fresh, event->missed);
    verify_delta = run_clock_delta(state->verify_wait_fresh, event->missed);
    if (!run_check_tick_stops(state, step_delta, verify_delta, out)) {
        (void)clockwake_after_tick(out, RUN_SLOT_CLOCK_WAKE, need, event);
    }
}

void run_state_on_input_done(run_state *state, const ev_head *head, const work_guest_input_done *event) {
    (void)head;
    (void)event;
    if (state->active != 0u && state->step_phase == WORK_PHASE_ACT) state->input_done = 1u;
}

void run_state_on_monitor_down(run_state *state, const ev_head *head, const work_guest_monitor_down *event) {
    (void)head;
    (void)event;
    state->monitor_down = 1u;
}

void run_state_on_monitor_up(run_state *state, const ev_head *head, const guest_monitor_up *event) {
    (void)head;
    (void)event;
    state->monitor_down = 0u;
}

void run_state_on_verify_timeout_set(run_state *state, const ev_head *head, const work_verify_timeout_set *event) {
    (void)head;
    if (event->timeout_ticks < WORK_VERIFY_TIMEOUT_MIN_TICKS ||
        event->timeout_ticks > WORK_VERIFY_TIMEOUT_MAX_TICKS) {
        return;
    }
    state->verify_timeout_ticks = event->timeout_ticks;
    state->verify_timeout_set = 1u;
}

void run_state_on_clock_tick(run_state *state, const ev_head *head, const clock_tick *event) {
    uint32_t step_delta;
    uint32_t verify_delta;
    (void)head;
    state->wake_s = 0u;
    if (state->active == 0u) return;
    step_delta = run_clock_delta(state->step_wait_fresh, event->missed);
    verify_delta = run_clock_delta(state->verify_wait_fresh, event->missed);
    state->step_wait_fresh = 0u;
    state->step_wait_ticks = run_add_ticks_sat(state->step_wait_ticks, step_delta);
    state->total_wait_ticks = run_add_ticks_sat(state->total_wait_ticks, step_delta);
    if (state->verify_asked_pending != 0u) {
        state->verify_wait_fresh = 0u;
        state->verify_wait_ticks = run_add_ticks_sat(state->verify_wait_ticks, verify_delta);
    }
}

void run_state_on_clock_wake(run_state *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}

void run_state_on_started(run_state *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    state->wake_s = 0u;
}
