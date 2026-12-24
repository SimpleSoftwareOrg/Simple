#include <string.h>

#include "systems/desk/work/run_rules/run_rules.h"
#include "systems/desk/work/run_plan/run_plan.h"

bool run_plan_is_page_plan(const run_state *state, const uint8_t plan_hash[WORK_HASH_BYTES]) {
    return state != NULL && state->has_page_plan != 0u && memcmp(state->page_plan_hash, plan_hash, WORK_HASH_BYTES) == 0;
}

uint16_t run_plan_wanted_problem(const run_state *state, const work_run_wanted *event) {
    if (state == NULL || event == NULL) return WORK_REJECT_BAD_PLAYBOOK;
    if (state->active != 0u || state->page_active != 0u || state->page_waits != 0u) return WORK_REJECT_BUSY;
    if ((event->flags & ~WORK_RUN_FLAG_MASK) != 0u) return WORK_REJECT_BAD_FLAGS;
    if (state->has_playbook == 0u) return WORK_REJECT_NO_PLAYBOOK;
    if (memcmp(event->playbook_hash, state->playbook_hash, WORK_HASH_BYTES) != 0) {
        return WORK_REJECT_HASH_MISMATCH;
    }
    if (!run_steps_array_ok(state->steps, state->step_count)) return WORK_REJECT_BAD_PLAYBOOK;
    return 0u;
}

void run_plan_build_started(const run_state *state, const work_run_wanted *event,
                            work_run_started *started) {
    uint32_t base_id;
    if (state == NULL || event == NULL || started == NULL) return;
    base_id = state->run_id >= state->last_run_id ? state->run_id : state->last_run_id;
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

uint32_t run_plan_readback_wait_limit(const run_state *state) {
    if (state == NULL || state->readback_wait_set == 0u) return WORK_READBACK_WAIT_DEFAULT_TICKS;
    if (state->readback_wait_ticks < WORK_READBACK_WAIT_MIN_TICKS ||
        state->readback_wait_ticks > WORK_READBACK_WAIT_MAX_TICKS) {
        return WORK_READBACK_WAIT_DEFAULT_TICKS;
    }
    return state->readback_wait_ticks;
}

uint32_t run_plan_verify_timeout_limit(const run_state *state) {
    if (state == NULL || state->verify_timeout_set == 0u) return WORK_VERIFY_TIMEOUT_DEFAULT_TICKS;
    if (state->verify_timeout_ticks < WORK_VERIFY_TIMEOUT_MIN_TICKS ||
        state->verify_timeout_ticks > WORK_VERIFY_TIMEOUT_MAX_TICKS) {
        return WORK_VERIFY_TIMEOUT_DEFAULT_TICKS;
    }
    return state->verify_timeout_ticks;
}

static bool run_plan_tick_exceeds_cap(const run_state *state, uint32_t delta) {
    uint32_t step_cap;
    uint32_t next_step;
    uint32_t next_total;
    if (state->step_index >= WORK_STEPS_MAX) return false;
    step_cap = state->steps[state->step_index].cap_ticks;
    next_step = run_add_ticks_sat(state->step_wait_ticks, delta);
    next_total = run_add_ticks_sat(state->total_wait_ticks, delta);
    if (step_cap > 0u && next_step >= step_cap) return true;
    return state->wait_budget_ticks > 0u && next_total >= state->wait_budget_ticks;
}

static uint8_t run_plan_readback_tick(const run_state *state, uint32_t delta, run_plan_stop *stop) {
    uint32_t limit = run_plan_readback_wait_limit(state);
    if (run_add_ticks_sat(state->step_wait_ticks, delta) < limit) return RUN_PLAN_TICK_HANDLED;
    *stop = (run_plan_stop){WORK_STEP_RES_UNKNOWN, WORK_RESULT_UNKNOWN, WORK_STOP_CAP_REACHED, WORK_NEXT_PERSON};
    return RUN_PLAN_TICK_STOP;
}

static uint8_t run_plan_verify_stop_reason(const run_state *state) {
    if (state->step_phase == WORK_PHASE_LOCATE) return WORK_STOP_CONTROL_MISSING;
    return WORK_STOP_VERIFIER_UNAVAILABLE;
}

static uint8_t run_plan_verify_tick(const run_state *state, uint32_t delta, run_plan_stop *stop) {
    if (state->verify_asked_pending == 0u) return RUN_PLAN_TICK_NONE;
    if (run_add_ticks_sat(state->verify_wait_ticks, delta) < run_plan_verify_timeout_limit(state)) {
        return RUN_PLAN_TICK_NONE;
    }
    *stop = (run_plan_stop){WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, run_plan_verify_stop_reason(state),
                            WORK_NEXT_PERSON};
    return RUN_PLAN_TICK_STOP;
}

static uint8_t run_plan_cap_tick(const run_state *state, uint32_t delta, run_plan_stop *stop) {
    if (!run_plan_tick_exceeds_cap(state, delta)) return RUN_PLAN_TICK_NONE;
    *stop = (run_plan_stop){WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_CAP_REACHED, WORK_NEXT_PERSON};
    return RUN_PLAN_TICK_STOP;
}

uint8_t run_plan_work_tick_action(const run_state *state, uint32_t delta, run_plan_stop *stop) {
    uint8_t action;
    if (state == NULL || stop == NULL) return RUN_PLAN_TICK_HANDLED;
    if (state->waiting_readback != 0u) return run_plan_readback_tick(state, delta, stop);
    if (state->step_index >= WORK_STEPS_MAX) return RUN_PLAN_TICK_HANDLED;
    action = run_plan_verify_tick(state, delta, stop);
    if (action != RUN_PLAN_TICK_NONE) return action;
    return run_plan_cap_tick(state, delta, stop);
}

uint8_t run_plan_clock_tick_action(const run_state *state, uint32_t step_delta,
                                   uint32_t verify_delta, run_plan_stop *stop) {
    uint8_t action;
    if (state == NULL || stop == NULL) return RUN_PLAN_TICK_HANDLED;
    if (state->waiting_readback != 0u) return run_plan_readback_tick(state, step_delta, stop);
    if (state->step_index >= WORK_STEPS_MAX) return RUN_PLAN_TICK_HANDLED;
    action = run_plan_verify_tick(state, verify_delta, stop);
    if (action != RUN_PLAN_TICK_NONE) return action;
    return run_plan_cap_tick(state, step_delta, stop);
}

run_plan_stop run_plan_stop_gate(uint8_t flags) {
    run_plan_stop spec = {WORK_STEP_RES_SKIPPED, WORK_RESULT_WAITS_PERSON, WORK_STOP_NONE, WORK_NEXT_PERSON};
    if ((flags & WORK_RUN_FLAG_PREPARE_ONLY) != 0u) return spec;
    if ((flags & WORK_RUN_FLAG_DRY_RUN) != 0u) {
        spec.run_result = WORK_RESULT_DONE;
        spec.next_action = WORK_NEXT_NONE;
        return spec;
    }
    spec.step_result = WORK_STEP_RES_STOPPED;
    spec.run_result = WORK_RESULT_STOPPED;
    spec.stop_reason = WORK_STOP_SUBMIT_GATE_CLOSED;
    return spec;
}

run_plan_stop run_plan_stop_refusal(const run_state *state) {
    if (run_plan_submit_step(state)) {
        return (run_plan_stop){WORK_STEP_RES_UNKNOWN, WORK_RESULT_UNKNOWN, WORK_STOP_VERIFIER_REFUSED, WORK_NEXT_PERSON};
    }
    return (run_plan_stop){WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_VERIFIER_REFUSED, WORK_NEXT_PERSON};
}

void run_plan_preview_stop(const run_state *state, const work_preview_ended *event,
                           work_run_stop_detail *detail, run_plan_stop *stop) {
    run_plan_stop spec = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_PREVIEW_DIFFERS, WORK_NEXT_PERSON};
    uint16_t field_idx;
    if (state == NULL || event == NULL || detail == NULL || stop == NULL) return;
    if (event->stop_reason >= 1u && event->stop_reason <= WORK_STOP_MAX) spec.stop_reason = event->stop_reason;
    field_idx = event->fields_checked;
    if (field_idx > 0u) field_idx -= 1u;
    memset(detail, 0, sizeof *detail);
    detail->run_id = state->run_id;
    detail->step_index = state->step_index <= WORK_STEP_INDEX_MAX ? state->step_index : 0u;
    detail->detail = field_idx;
    detail->stop_reason = spec.stop_reason;
    *stop = spec;
}

void run_plan_reject_event(uint32_t run_id, uint16_t reason, uint16_t detail, work_rejected *event) {
    if (event == NULL) return;
    memset(event, 0, sizeof *event);
    event->run_id = run_id;
    event->reason = reason;
    event->detail = detail;
}

void run_plan_step_ended_for_stop(const run_plan_stop_ctx *ctx, uint16_t step_index, run_plan_stop spec,
                                  work_step_ended *event) {
    uint16_t safe_step;
    if (ctx == NULL || event == NULL) return;
    safe_step = step_index > WORK_STEP_INDEX_MAX ? WORK_STEP_INDEX_MAX : step_index;
    memset(event, 0, sizeof *event);
    event->run_id = ctx->run_id;
    event->step_index = safe_step;
    event->result = spec.step_result;
    event->stop_reason = spec.stop_reason;
}

void run_plan_run_ended_for_stop(const run_plan_stop_ctx *ctx, uint16_t step_index, run_plan_stop spec,
                                 work_run_ended *event) {
    uint16_t safe_step;
    if (ctx == NULL || event == NULL) return;
    safe_step = step_index > WORK_STEP_INDEX_MAX ? WORK_STEP_INDEX_MAX : step_index;
    memset(event, 0, sizeof *event);
    memcpy(event->job_id, ctx->job_id, sizeof event->job_id);
    memcpy(event->pub_id, ctx->pub_id, sizeof event->pub_id);
    event->run_id = ctx->run_id;
    event->last_step = safe_step;
    event->result = spec.run_result;
    event->stop_reason = spec.stop_reason;
    event->next_action = spec.next_action;
}

void run_plan_readback_ended(const run_state *state, const work_readback_ended *event,
                             work_run_ended *run_end) {
    if (state == NULL || event == NULL || run_end == NULL) return;
    memset(run_end, 0, sizeof *run_end);
    memcpy(run_end->job_id, state->active_job_id, sizeof run_end->job_id);
    memcpy(run_end->pub_id, state->active_pub_id, sizeof run_end->pub_id);
    run_end->run_id = state->run_id;
    run_end->last_step = state->step_index <= WORK_STEP_INDEX_MAX ? state->step_index : 0u;
    if (event->result == WORK_RB_RES_LIVE) {
        run_end->result = WORK_RESULT_DONE;
        return;
    }
    run_end->result = WORK_RESULT_UNKNOWN;
    run_end->stop_reason = event->stop_reason <= WORK_STOP_MAX ? event->stop_reason : WORK_STOP_NONE;
    run_end->next_action = event->next_action <= WORK_NEXT_MAX ? event->next_action : WORK_NEXT_PERSON;
}
