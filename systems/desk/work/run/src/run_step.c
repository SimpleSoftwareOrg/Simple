#include <string.h>

#include "systems/desk/work/run/src/run_glue.h"

static bool run_emit_move_step(const run_step *step, uint16_t site_id, ev_out *out) {
    guest_input_move_wanted event = {0};
    event.pos_x = step->pos_x;
    event.pos_y = step->pos_y;
    event.site_id = site_id;
    return run_emit_guest_input_move_wanted(out, &event);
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
    work_guest_type_wanted event = {0};
    uint16_t text_len = run_ref_allowed(step->kind, step->text_ref) ? run_cstr_len(step->text_ref, WORK_NAME_BYTES) : 0u;
    unsigned char *tail;
    event.text_bytes = text_len;
    tail = run_emit_guest_input_type_wanted(out, &event, text_len);
    if (tail == NULL) return false;
    if (text_len > 0u) memcpy(tail, step->text_ref, text_len);
    ev_commit(out);
    return true;
}

static bool run_emit_key_step(const run_step *step, uint8_t modifiers, uint16_t site_id, ev_out *out) {
    guest_input_key_wanted event = {0};
    bool allowed = run_key_chord_allowed(step->key_code, modifiers);
    event.key_code = allowed ? step->key_code : 0u;
    event.site_id = site_id;
    event.modifiers = allowed ? modifiers : 0u;
    return run_emit_guest_input_key_wanted(out, &event);
}





static bool run_emit_bound_type(const run_state *state, const run_stop_ctx *ctx, uint16_t step_index, ev_out *out) {
    work_guest_blob_type_wanted event;
    if (!run_plan_bound_type(state, ctx->site_id, step_index, &event)) return false;
    return run_emit_guest_input_blob_type_wanted(out, &event);
}

static bool run_emit_bound_upload(const run_state *state, const run_stop_ctx *ctx, uint16_t step_index, ev_out *out) {
    static const char default_dir[] = "/media";
    uint8_t slot_idx = run_media_slot_idx(state->steps[step_index].text_ref);
    const char *dir = state->media_dir_len > 0u ? state->media_dir : default_dir;
    uint32_t dir_len = state->media_dir_len > 0u ? state->media_dir_len : sizeof default_dir - 1u;
    uint32_t sep = (dir_len == 1u && dir[0] == '/') ? 0u : 1u;
    uint16_t total = run_u16_of(dir_len + sep + WORK_MEDIA_NAME_BYTES);
    work_guest_type_wanted event = {.text_bytes = total};
    unsigned char *tail;
    (void)ctx;
    if (slot_idx >= state->bound_image_count || slot_idx >= WORK_CONTENT_IMAGES_MAX || total > WORK_MEDIA_DIR_MAX + 1u + WORK_MEDIA_NAME_BYTES) return false;
    tail = run_emit_guest_input_type_wanted(out, &event, total);
    if (tail == NULL) return false;
    run_write_media_path(tail, dir, dir_len, slot_idx);
    ev_commit(out);
    return true;
}

static uint8_t run_step_start_phase(const work_step *step) {
    if (step->kind == WORK_STEP_MOVE && (step->flags & WORK_STEP_FLAG_LOCATE) != 0u) return WORK_PHASE_LOCATE;
    return step->kind == WORK_STEP_WAIT ? WORK_PHASE_CAPTURE : WORK_PHASE_ACT;
}

bool run_emit_step_input(const run_state *state, const run_stop_ctx *ctx, uint16_t step_index, ev_out *out) {
    const run_step *step = &state->steps[step_index];
    if (step->kind == WORK_STEP_MOVE) {
        if ((step->flags & WORK_STEP_FLAG_LOCATE) != 0u) return run_emit_capture_for_step(step_index, out);
        return run_emit_move_step(step, ctx->site_id, out);
    }
    if (step->kind == WORK_STEP_CLICK) return run_emit_click_step(step, ctx->site_id, out);
    if (step->kind == WORK_STEP_TYPE) {
        return run_job_is_bound(state->bound_valid, state->bound_job_id, ctx->job_id) ? run_emit_bound_type(state, ctx, step_index, out)
                                                    : run_emit_type_step(step, out);
    }
    if (step->kind == WORK_STEP_UPLOAD) {
        return run_job_is_bound(state->bound_valid, state->bound_job_id, ctx->job_id) ? run_emit_bound_upload(state, ctx, step_index, out)
                                                    : run_emit_type_step(step, out);
    }
    if (step->kind == WORK_STEP_KEY) return run_emit_key_step(step, run_step_modifiers(state, step_index), ctx->site_id, out);
    return run_emit_capture_for_step(step_index, out);
}

bool run_emit_input_for_step(const run_state *state, uint16_t step_index, ev_out *out) {
    run_stop_ctx ctx = {.run_id = state->run_id, .site_id = state->active_site_id};
    memcpy(ctx.job_id, state->active_job_id, sizeof ctx.job_id);
    memcpy(ctx.pub_id, state->active_pub_id, sizeof ctx.pub_id);
    return run_emit_step_input(state, &ctx, step_index, out);
}

bool run_emit_capture_for_step(uint16_t step_index, ev_out *out) {
    guest_screen_wanted event = {0};
    event.step_num = step_index;
    event.short_lived = 0;
    return run_emit_guest_screen_wanted(out, &event);
}

static void run_emit_step_start_row(ev_out *out, uint32_t run_id, uint16_t step_index,
                                    const work_step *step) {
    work_step_started event = {0};
    event.run_id = run_id;
    event.step_index = step_index;
    event.step_kind = step->kind;
    event.phase = run_step_start_phase(step);
    event.attempt = 1;
    run_emit_work_step_started(out, &event);
}

static void run_emit_unstarted_stop_ctx(const run_stop_ctx *ctx, ev_out *out, uint16_t step_index,
                                        run_stop_spec spec) {
    work_run_ended run_end;
    run_plan_run_ended_for_stop(ctx, step_index, spec, &run_end);
    run_emit_work_run_ended(out, &run_end);
}

static void run_emit_unstarted_stop(const run_state *state, ev_out *out, uint16_t step_index,
                                    run_stop_spec spec) {
    run_stop_ctx ctx = {0};
    ctx.run_id = state->run_id;
    memcpy(ctx.job_id, state->active_job_id, sizeof ctx.job_id);
    memcpy(ctx.pub_id, state->active_pub_id, sizeof ctx.pub_id);
    run_emit_unstarted_stop_ctx(&ctx, out, step_index, spec);
}

static void run_emit_gate_decision_ctx(const run_stop_ctx *ctx, ev_out *out, uint16_t step_index, uint8_t flags) {
    run_stop_spec spec = run_plan_stop_gate(flags);
    run_emit_unstarted_stop_ctx(ctx, out, step_index, spec);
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
    if (step_index >= state->step_count || step_index >= RUN_MAX_STEPS || state->steps_taken >= run_effective_step_cap(state->step_cap)) {
        run_emit_unstarted_stop(state, out, step_index >= state->step_count ? state->step_index : step_index, stop);
        return;
    }
    if (!run_plan_step_runnable(state, step_index)) {
        stop.stop_reason = WORK_STOP_UNEXPECTED_SCREEN;
        run_emit_unstarted_stop(state, out, step_index, stop);
        return;
    }
    if (run_step_is_gate(state->steps, state->step_count, state->gate_step, step_index) &&
        ((state->active_flags & WORK_RUN_FLAG_MASK) != 0u || state->gate_open == 0u)) {
        run_emit_gate_decision(state, out, step_index, state->active_flags);
        return;
    }
    run_emit_step_start_row(out, state->run_id, step_index, &state->steps[step_index]);
    if (!run_emit_input_for_step(state, step_index, out)) return;
    run_wake_after_step(state, out);
}

void run_start_step_after_wanted(const run_state *state, const work_run_started *started, ev_out *out) {
    run_stop_ctx ctx = {.run_id = started->run_id, .site_id = started->site_id};
    memcpy(ctx.job_id, started->job_id, sizeof ctx.job_id);
    memcpy(ctx.pub_id, started->pub_id, sizeof ctx.pub_id);
    if (!run_plan_bound_ready(state, started->job_id, 0u)) {
        run_stop_spec stop = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_UNEXPECTED_SCREEN, WORK_NEXT_PERSON};
        run_emit_unstarted_stop_ctx(&ctx, out, 0u, stop);
        return;
    }
    if (run_step_is_gate(state->steps, state->step_count, state->gate_step, 0u)) {
        run_emit_gate_decision_ctx(&ctx, out, 0u, started->flags);
        return;
    }
    run_emit_step_start_row(out, started->run_id, 0u, &state->steps[0]);
    if (!run_emit_step_input(state, &ctx, 0u, out)) return;
    run_wake_after_step(state, out);
}

void run_retry_step(const run_state *state, uint32_t attempt, ev_out *out) {
    work_step_started event = {0};
    uint8_t step_kind;
    if (state->step_index >= RUN_MAX_STEPS || !run_step_kind_ok(state->steps[state->step_index].kind)) return;
    if (!run_plan_step_runnable(state, state->step_index)) {
        run_stop_spec stop = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_UNEXPECTED_SCREEN, WORK_NEXT_PERSON};
        run_emit_stop(state, out, state->step_index, stop);
        return;
    }
    step_kind = state->steps[state->step_index].kind;
    event.run_id = state->run_id;
    event.step_index = state->step_index;
    event.step_kind = step_kind;
    event.phase = run_step_start_phase(&state->steps[state->step_index]);
    event.attempt = attempt;
    run_emit_work_step_started(out, &event);
    if (run_emit_input_for_step(state, state->step_index, out)) run_wake_after_step(state, out);
}



bool run_emit_typed_for_preview(const run_state *state, ev_out *out) {
    run_plan_typed_scan scan;
    work_typed_content content;
    work_typed_fields header;
    unsigned char *tail;
    if (!run_plan_typed_begin(state, &scan, &content, &header)) return false;
    run_emit_work_typed_content(out, &content);
    tail = run_emit_work_typed_fields(out, &header, (uint32_t)scan.count * WORK_TYPED_FIELD_BYTES);
    if (tail == NULL) return true;
    if (!run_plan_typed_write(state, &scan, tail, (uint32_t)scan.count * WORK_TYPED_FIELD_BYTES)) return true;
    ev_commit(out);
    return true;
}

void run_on_rb_wait_set(const ev_view *view, const ev_head *head, const work_readback_wait_set *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    (void)head;
    if (state == NULL) return;
    if (event->wait_ticks < WORK_READBACK_WAIT_MIN_TICKS || event->wait_ticks > WORK_READBACK_WAIT_MAX_TICKS) {
        run_emit_reject(out, state->run_id, WORK_REJECT_BAD_STEP, 0u);
    }
}

void run_on_stop_wanted(const ev_view *view, const ev_head *head, const work_run_stop_wanted *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    run_stop_spec spec = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_NONE, WORK_NEXT_NONE};
    (void)head;
    if (state == NULL || state->active == 0u) return;
    if (!run_plan_stop_matches(state, event)) return;
    if (run_plan_submit_step(state)) {
        if (event->reason == WORK_STOP_REQ_NOT_SENDABLE) return;
        spec.step_result = WORK_STEP_RES_UNKNOWN;
        spec.run_result = WORK_RESULT_UNKNOWN;
        spec.next_action = WORK_NEXT_PERSON;
    }
    run_emit_stop(state, out, state->step_index, spec);
}

uint32_t run_readback_wait_limit(const run_state *state) {
    return run_plan_readback_wait_limit(state);
}
