#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/work/run/src/run_glue.h"

typedef struct run_field_name_row {
    const char *name;
    uint8_t code;
} run_field_name_row;

static const run_field_name_row run_field_names[] = {
    {"title", WORK_FIELD_TITLE},
    {"short_text", WORK_FIELD_SHORT_TEXT},
    {"body_text", WORK_FIELD_BODY_TEXT},
    {"event_date", WORK_FIELD_EVENT_DATE},
    {"event_time", WORK_FIELD_EVENT_TIME},
    {"lineup", WORK_FIELD_LINEUP},
    {"dress_code", WORK_FIELD_DRESS_CODE},
    {"ticket_note", WORK_FIELD_TICKET_NOTE},
    {"event_url", WORK_FIELD_EVENT_URL},
    {"image_1", WORK_FIELD_IMAGE_COUNT},
    {"image_2", WORK_FIELD_IMAGE_COUNT},
    {"image_3", WORK_FIELD_IMAGE_COUNT},
    {"image_4", WORK_FIELD_IMAGE_COUNT},
};

static uint16_t run_cstr_len(const char *text, uint16_t limit) {
    uint16_t length = 0;
    while (length < limit && text[length] != '\0') {
        length += 1u;
    }
    return length;
}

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

static uint8_t run_field_code_for_ref(const char *text_ref);

static bool run_ref_allowed(uint8_t step_kind, const char *text_ref) {
    uint8_t code = run_field_code_for_ref(text_ref);
    if (step_kind == WORK_STEP_TYPE) return code >= WORK_FIELD_TITLE && code <= WORK_FIELD_EVENT_URL;
    if (step_kind == WORK_STEP_UPLOAD) return code == WORK_FIELD_IMAGE_COUNT;
    return false;
}

static bool run_key_allowed(uint16_t key_code) {
    return key_code == GUEST_KEY_ENTER || key_code == GUEST_KEY_TAB || key_code == GUEST_KEY_ESCAPE ||
           key_code == GUEST_KEY_BACKSPACE || key_code == GUEST_KEY_ARROW_DOWN ||
           key_code == GUEST_KEY_ARROW_UP || key_code == GUEST_KEY_SPACE;
}

static bool run_emit_type_step(const run_step *step, ev_out *out) {
    guest_input_type_wanted event = {0};
    uint16_t text_len = run_ref_allowed(step->kind, step->text_ref) ? run_cstr_len(step->text_ref, WORK_NAME_BYTES) : 0u;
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
    event.key_code = run_key_allowed(step->key_code) ? step->key_code : 0u;
    event.site_id = site_id;
    event.modifiers = 0u;
    event.flags = 0u;
    return run_emit_guest_input_key_wanted(out, &event);
}

bool run_emit_step_input(const run_step *step, uint16_t site_id, uint16_t step_index, ev_out *out) {
    if (step->kind == WORK_STEP_MOVE) return run_emit_move_step(step, site_id, out);
    if (step->kind == WORK_STEP_CLICK) return run_emit_click_step(step, site_id, out);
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

static void run_emit_unstarted_stop_ctx(const run_stop_ctx *ctx, ev_out *out, uint16_t step_index,
                                        run_stop_spec spec) {
    work_run_ended run_end = {0};
    memcpy(run_end.job_id, ctx->job_id, sizeof run_end.job_id);
    memcpy(run_end.pub_id, ctx->pub_id, sizeof run_end.pub_id);
    run_end.run_id = ctx->run_id;
    run_end.last_step = step_index > WORK_STEP_INDEX_MAX ? WORK_STEP_INDEX_MAX : step_index;
    run_end.result = spec.run_result;
    run_end.stop_reason = spec.stop_reason;
    run_end.next_action = spec.next_action;
    (void)run_emit_work_run_ended(out, &run_end);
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
    run_stop_spec spec = {WORK_STEP_RES_SKIPPED, WORK_RESULT_WAITS_PERSON, WORK_STOP_NONE, WORK_NEXT_PERSON};
    if ((flags & WORK_RUN_FLAG_PREPARE_ONLY) != 0u) {
        run_emit_unstarted_stop_ctx(ctx, out, step_index, spec);
        return;
    }
    if ((flags & WORK_RUN_FLAG_DRY_RUN) != 0u) {
        spec.run_result = WORK_RESULT_DONE;
        spec.next_action = WORK_NEXT_NONE;
        run_emit_unstarted_stop_ctx(ctx, out, step_index, spec);
        return;
    }
    spec.step_result = WORK_STEP_RES_STOPPED;
    spec.run_result = WORK_RESULT_STOPPED;
    spec.stop_reason = WORK_STOP_SUBMIT_GATE_CLOSED;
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
    if (step_index >= state->step_count || step_index >= RUN_MAX_STEPS ||
        state->steps_taken >= run_effective_step_cap(state)) {
        run_emit_unstarted_stop(state, out, step_index >= state->step_count ? state->step_index : step_index, stop);
        return;
    }
    if (!run_step_kind_ok(state->steps[step_index].kind)) {
        stop.stop_reason = WORK_STOP_UNEXPECTED_SCREEN;
        run_emit_unstarted_stop(state, out, step_index, stop);
        return;
    }
    if (run_step_is_gate(state, step_index) && ((state->active_flags & WORK_RUN_FLAG_MASK) != 0u || state->gate_open == 0u)) {
        run_emit_gate_decision(state, out, step_index, state->active_flags);
        return;
    }
    (void)run_emit_step_start_row(out, state->run_id, step_index, state->steps[step_index].kind);
    (void)run_emit_input_for_step(state, step_index, out);
    run_wake_after_step(state, out);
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
    run_wake_after_step(state, out);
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
    run_wake_after_step(state, out);
}

static uint8_t run_field_code_for_ref(const char *text_ref) {
    uint16_t length = run_cstr_len(text_ref, WORK_NAME_BYTES);
    uint32_t row_count = sizeof run_field_names / sizeof run_field_names[0];
    for (uint32_t index = 0; index < row_count; index++) {
        size_t name_len = strlen(run_field_names[index].name);
        if (name_len == length && memcmp(text_ref, run_field_names[index].name, name_len) == 0) {
            return run_field_names[index].code;
        }
    }
    return WORK_FIELD_NONE;
}

static void run_record_step_code(uint16_t *indices, uint8_t *codes, uint16_t *count, uint16_t step_index) {
    uint8_t code = codes[WORK_TYPED_FIELDS_MAX];
    for (uint16_t slot = 0; slot < *count; slot++) {
        if (codes[slot] == code) {
            indices[slot] = step_index;
            return;
        }
    }
    if (*count < WORK_TYPED_FIELDS_MAX) {
        indices[*count] = step_index;
        codes[*count] = code;
        *count += 1u;
    }
}

static uint16_t run_collect_typed_steps(const run_state *state, uint16_t *indices, uint8_t *codes) {
    uint16_t count = 0u;
    uint16_t limit = state->step_count <= RUN_MAX_STEPS ? state->step_count : RUN_MAX_STEPS;
    for (uint16_t index = 0; index <= state->step_index && index < limit; index++) {
        uint8_t kind = state->steps[index].kind;
        uint8_t code;
        if (kind != WORK_STEP_TYPE && kind != WORK_STEP_UPLOAD) continue;
        code = run_field_code_for_ref(state->steps[index].text_ref);
        if (code == WORK_FIELD_NONE) continue;
        codes[WORK_TYPED_FIELDS_MAX] = code;
        run_record_step_code(indices, codes, &count, index);
    }
    return count;
}

static void run_write_typed_records(const run_state *state, const uint16_t *indices,
                                    uint16_t count, unsigned char *tail) {
    for (uint16_t slot = 0; slot < count; slot++) {
        const run_step *step = &state->steps[indices[slot]];
        uint16_t length = run_cstr_len(step->text_ref, WORK_NAME_BYTES);
        work_typed_field record = {0};
        if (sha256_of(step->text_ref, length, record.field_hash)) {
            record.field_len = length;
            record.field_code = run_field_code_for_ref(step->text_ref);
        }
        memcpy(tail + (uint32_t)slot * WORK_TYPED_FIELD_BYTES, &record, sizeof record);
    }
}

static void run_emit_typed_header_and_tail(const run_state *state, const uint16_t *indices,
                                           uint16_t count, ev_out *out) {
    work_typed_content typed = {0};
    work_typed_fields header = {0};
    unsigned char *tail;
    memcpy(typed.content_hash, state->active_content_hash, WORK_HASH_BYTES);
    typed.run_id = state->run_id;
    typed.step_index = state->step_index;
    (void)run_emit_work_typed_content(out, &typed);
    memcpy(header.content_hash, state->active_content_hash, WORK_HASH_BYTES);
    header.run_id = state->run_id;
    header.step_index = state->step_index;
    header.field_count = count;
    tail = run_emit_work_typed_fields(out, &header, (uint32_t)count * WORK_TYPED_FIELD_BYTES);
    if (tail == NULL) return;
    run_write_typed_records(state, indices, count, tail);
    ev_commit(out);
}

bool run_emit_typed_for_preview(const run_state *state, ev_out *out) {
    uint16_t indices[WORK_TYPED_FIELDS_MAX];
    uint8_t codes[WORK_TYPED_FIELDS_MAX + 1u];
    uint16_t count;
    if (state->step_index > WORK_STEP_INDEX_MAX) return false;
    count = run_collect_typed_steps(state, indices, codes);
    if (count == 0u) return false;
    run_emit_typed_header_and_tail(state, indices, count, out);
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

static bool run_stop_job_matches(const run_state *state, const work_run_stop_wanted *event) {
    static const uint8_t zero_id[WORK_JOB_ID_BYTES] = {0};
    if (event->run_id != 0u && event->run_id != state->run_id) return false;
    if (memcmp(event->job_id, zero_id, WORK_JOB_ID_BYTES) != 0 &&
        memcmp(event->job_id, state->active_job_id, WORK_JOB_ID_BYTES) != 0) {
        return false;
    }
    return true;
}

static bool run_in_submit_step(const run_state *state) {
    if (state->waiting_readback != 0u) return true;
    if (state->step_phase == WORK_PHASE_NONE || state->step_index >= RUN_MAX_STEPS) return false;
    return (state->steps[state->step_index].flags & WORK_STEP_FLAG_SUBMIT) != 0u;
}

void run_on_stop_wanted(const ev_view *view, const ev_head *head, const work_run_stop_wanted *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    run_stop_spec spec = {WORK_STEP_RES_STOPPED, WORK_RESULT_STOPPED, WORK_STOP_NONE, WORK_NEXT_NONE};
    (void)head;
    if (state == NULL || state->active == 0u || !run_stop_job_matches(state, event)) return;
    if (run_in_submit_step(state)) {
        spec.step_result = WORK_STEP_RES_UNKNOWN;
        spec.run_result = WORK_RESULT_UNKNOWN;
        spec.next_action = WORK_NEXT_PERSON;
    }
    run_emit_stop(state, out, state->step_index, spec);
}

uint32_t run_readback_wait_limit(const run_state *state) {
    if (state == NULL || state->readback_wait_set == 0u) return WORK_READBACK_WAIT_DEFAULT_TICKS;
    if (state->readback_wait_ticks < WORK_READBACK_WAIT_MIN_TICKS ||
        state->readback_wait_ticks > WORK_READBACK_WAIT_MAX_TICKS) {
        return WORK_READBACK_WAIT_DEFAULT_TICKS;
    }
    return state->readback_wait_ticks;
}
