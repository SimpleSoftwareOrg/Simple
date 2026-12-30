#include <string.h>

#include "systems/desk/work/verify/src/verify_glue.h"

uint32_t verify_verify_timeout_limit(const verify_state *state) {
    if (state == NULL || state->verify_timeout_set == 0u) return WORK_VERIFY_TIMEOUT_DEFAULT_TICKS;
    if (state->verify_timeout_ticks < WORK_VERIFY_TIMEOUT_MIN_TICKS ||
        state->verify_timeout_ticks > WORK_VERIFY_TIMEOUT_MAX_TICKS) {
        return WORK_VERIFY_TIMEOUT_DEFAULT_TICKS;
    }
    return state->verify_timeout_ticks;
}

uint32_t verify_readback_defer_limit(const verify_state *state) {
    if (state == NULL || state->rb_defer_set == 0u) return WORK_READBACK_WAIT_DEFAULT_TICKS;
    if (state->rb_defer_limit < WORK_READBACK_WAIT_MIN_TICKS ||
        state->rb_defer_limit > WORK_READBACK_WAIT_MAX_TICKS) {
        return WORK_READBACK_WAIT_DEFAULT_TICKS;
    }
    return state->rb_defer_limit;
}

uint32_t verify_verify_wait_ticks(const verify_state *state) {
    return state == NULL ? 0u : state->verify_wait_ticks;
}

void verify_wake_after_step(const verify_state *state, ev_out *out) {
    clockwake_need need = {.seconds = 1u, .data_time = false};
    clockwake_after_step(out, VERIFY_SLOT_CLOCK_WAKE, need, state->wake_s);
}

void verify_wake_after_start(ev_out *out) {
    clockwake_need need = {.seconds = 1u, .data_time = false};
    clockwake_after_start(out, VERIFY_SLOT_CLOCK_WAKE, need);
}

void verify_on_verify_timeout_set(const ev_view *view, const ev_head *head, const work_verify_timeout_set *event,
                                  ev_out *out) {
    const verify_state *state = verify_read_state(view);
    (void)head;
    if (state == NULL) return;
    if (event->timeout_ticks < WORK_VERIFY_TIMEOUT_MIN_TICKS ||
        event->timeout_ticks > WORK_VERIFY_TIMEOUT_MAX_TICKS) {
        verify_emit_reject(out, state->run_id, WORK_REJECT_BAD_STEP, 0u);
    }
}

void verify_on_console_unlocked(const ev_view *view, const ev_head *head, const guest_console_unlocked *event,
                                ev_out *out) {
    const verify_state *state = verify_read_state(view);
    (void)head;
    (void)event;
    if (state == NULL || state->readback_phase != VERIFY_RB_DEFERRED) return;
    verify_wake_after_step(state, out);
}

static void verify_rb_defer_start(const verify_state *state, ev_out *out) {
    work_readback_started started = {0};
    uint16_t max_tries = verify_rules_effective_max_tries(state->readback_max_tries);
    if (state->has_readback == 0u || state->readback_step_count == 0u || state->readback_tries >= max_tries) {
        verify_rb_end_spec spec = {WORK_RB_RES_UNKNOWN, WORK_NEXT_PERSON, WORK_STOP_NONE, state->readback_tries};
        verify_readback_emit_end(state, out, spec, state->last_frame_hash);
        return;
    }
    memcpy(started.job_id, state->readback_job_id, sizeof started.job_id);
    memcpy(started.pub_id, state->readback_pub_id, sizeof started.pub_id);
    started.run_id = state->readback_run_id;
    started.try_index = state->readback_tries;
    started.try_index += 1u;
    started.max_tries = max_tries;
    started.trigger = WORK_RB_TRIGGER_UNKNOWN;
    verify_emit_readback_started(out, &started);
    verify_readback_emit_step(state, 0u, out);
}

static bool verify_deferred_waits(const verify_state *state, uint32_t rb_delta) {
    return state->console_locked != 0u &&
           verify_rules_add_ticks_sat(state->readback_wait_ticks, rb_delta) < verify_readback_defer_limit(state);
}

static void verify_handle_deferred_tick(const verify_state *state, uint32_t rb_delta, ev_out *out) {
    if (state->console_locked == 0u) {
        verify_rb_defer_start(state, out);
        return;
    }
    if (!verify_deferred_waits(state, rb_delta)) {
        verify_rb_end_spec spec = {WORK_RB_RES_UNKNOWN, WORK_NEXT_PERSON, WORK_STOP_PERSON_AT_CONSOLE,
                                   state->readback_tries};
        verify_readback_emit_end(state, out, spec, state->last_frame_hash);
    }
}

static bool verify_answer_asked(const verify_state *state) {
    return state->waiting_verify != 0u &&
           (state->preview_phase == VERIFY_PV_ASKING || state->readback_phase == VERIFY_RB_WAIT_VERIFY);
}

static bool verify_answer_in_time(const verify_state *state, uint32_t verify_delta) {
    return verify_rules_add_ticks_sat(state->verify_wait_ticks, verify_delta) < verify_verify_timeout_limit(state);
}

static void verify_handle_verify_timeout(const verify_state *state, ev_out *out) {
    if (state->preview_phase == VERIFY_PV_ASKING) {
        verify_preview_timeout(state, out);
    } else {
        verify_rb_end_spec spec = {WORK_RB_RES_UNKNOWN, WORK_NEXT_PERSON, WORK_STOP_VERIFIER_UNAVAILABLE,
                                   state->readback_tries};
        verify_readback_emit_end(state, out, spec, state->readback_frame_hash);
    }
}

void verify_handle_tick(const verify_state *state, uint32_t rb_delta, uint32_t verify_delta, ev_out *out) {
    if (verify_answer_asked(state)) {
        if (!verify_answer_in_time(state, verify_delta)) verify_handle_verify_timeout(state, out);
        return;
    }
    if (state->readback_phase == VERIFY_RB_DEFERRED) verify_handle_deferred_tick(state, rb_delta, out);
    if (state->readback_phase == VERIFY_RB_WALKING || state->readback_phase == VERIFY_RB_WAIT_RETRY) {
        verify_readback_on_tick(state, rb_delta, out);
    }
}

static bool verify_goes_on(const verify_state *state, uint32_t rb_delta, uint32_t verify_delta) {
    if (verify_answer_asked(state)) return verify_answer_in_time(state, verify_delta);
    if (state->readback_phase == VERIFY_RB_DEFERRED) {
        if (state->console_locked != 0u) return verify_deferred_waits(state, rb_delta);
        return state->has_readback != 0u && state->readback_step_count > 0u;
    }
    return state->readback_phase == VERIFY_RB_WALKING || state->readback_phase == VERIFY_RB_WAIT_RETRY;
}

void verify_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const verify_state *state = verify_read_state(view);
    uint32_t rb_delta;
    uint32_t verify_delta;
    clockwake_need need = {.seconds = 1u, .data_time = false};
    (void)head;
    if (state == NULL) return;
    rb_delta = verify_rules_clock_delta(state->rb_wait_fresh, event->missed);
    verify_delta = verify_rules_clock_delta(state->verify_wait_fresh, event->missed);
    verify_handle_tick(state, rb_delta, verify_delta, out);
    if (verify_goes_on(state, rb_delta, verify_delta)) {
        clockwake_after_tick(out, VERIFY_SLOT_CLOCK_WAKE, need, event);
    }
}

void verify_fold_tick(verify_state *state, uint32_t rb_delta, uint32_t verify_delta) {
    if ((state->preview_phase == VERIFY_PV_ASKING || state->readback_phase == VERIFY_RB_WAIT_VERIFY) &&
        state->waiting_verify != 0u) {
        state->verify_wait_fresh = 0u;
        state->verify_wait_ticks = verify_rules_add_ticks_sat(state->verify_wait_ticks, verify_delta);
    }
    if (state->readback_phase == VERIFY_RB_WALKING) {
        state->readback_phase = VERIFY_RB_WAIT_FRAME;
        return;
    }
    if (state->readback_phase == VERIFY_RB_WAIT_RETRY ||
        (state->readback_phase == VERIFY_RB_DEFERRED && state->console_locked != 0u)) {
        state->rb_wait_fresh = 0u;
        state->readback_wait_ticks = verify_rules_add_ticks_sat(state->readback_wait_ticks, rb_delta);
    }
}

void verify_fold_defer_from_active(verify_state *state, uint8_t trigger) {
    memcpy(state->readback_job_id, state->active_job_id, sizeof state->readback_job_id);
    memcpy(state->readback_pub_id, state->active_pub_id, sizeof state->readback_pub_id);
    state->readback_run_id = state->run_id;
    state->readback_tries = 0u;
    state->readback_max_tries = verify_rules_effective_max_tries(state->readback_max_tries);
    state->readback_trigger = trigger;
    state->readback_step_index = 0u;
    state->readback_wait_ticks = 0u;
    state->rb_wait_fresh = 1u;
    state->readback_url_len = 0u;
    state->readback_result = 0u;
    state->readback_stop_reason = 0u;
    state->readback_started_for_run = 1u;
    state->waiting_verify = 0u;
    state->readback_phase = VERIFY_RB_DEFERRED;
}

void verify_state_on_clock_tick(verify_state *state, const ev_head *head, const clock_tick *event) {
    uint32_t rb_delta;
    uint32_t verify_delta;
    (void)head;
    state->wake_s = 0u;
    rb_delta = verify_rules_clock_delta(state->rb_wait_fresh, event->missed);
    verify_delta = verify_rules_clock_delta(state->verify_wait_fresh, event->missed);
    verify_fold_tick(state, rb_delta, verify_delta);
}

void verify_state_on_clock_wake(verify_state *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}

void verify_state_on_started(verify_state *state, const ev_head *head, const ev_started *event) {
    uint16_t max_tries = verify_rules_effective_max_tries(state->readback_max_tries);
    (void)head;
    (void)event;
    state->console_locked = 1u;
    state->wake_s = 0u;
    if (state->readback_phase >= VERIFY_RB_WALKING && state->readback_phase <= VERIFY_RB_DEFERRED) {
        if (state->has_readback != 0u && state->readback_step_count > 0u && state->readback_tries < max_tries) {
            state->readback_phase = VERIFY_RB_DEFERRED;
            state->readback_wait_ticks = 0u;
            state->rb_wait_fresh = 1u;
            state->waiting_verify = 0u;
        }
    }
}

void verify_state_on_step_ended(verify_state *state, const ev_head *head, const work_step_ended *event) {
    (void)head;
    if (state->console_locked == 0u || state->readback_started_for_run != 0u) return;
    if (state->has_readback == 0u || state->readback_step_count == 0u || event->run_id != state->run_id) return;
    if (!verify_rules_step_in_mask(state->submit_mask, event->step_index)) return;
    if (event->result == WORK_STEP_RES_OK || event->result == WORK_STEP_RES_UNKNOWN) {
        verify_fold_defer_from_active(state, WORK_RB_TRIGGER_SUBMIT);
    }
}

void verify_state_on_verify_timeout_set(verify_state *state, const ev_head *head,
                                        const work_verify_timeout_set *event) {
    (void)head;
    if (event->timeout_ticks < WORK_VERIFY_TIMEOUT_MIN_TICKS ||
        event->timeout_ticks > WORK_VERIFY_TIMEOUT_MAX_TICKS) {
        return;
    }
    state->verify_timeout_ticks = event->timeout_ticks;
    state->verify_timeout_set = 1u;
}

void verify_state_on_rb_wait_set(verify_state *state, const ev_head *head, const work_readback_wait_set *event) {
    (void)head;
    if (event->wait_ticks < WORK_READBACK_WAIT_MIN_TICKS || event->wait_ticks > WORK_READBACK_WAIT_MAX_TICKS) return;
    state->rb_defer_limit = event->wait_ticks;
    state->rb_defer_set = 1u;
}
