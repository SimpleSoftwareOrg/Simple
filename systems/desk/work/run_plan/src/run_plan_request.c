#include <string.h>

#include "systems/desk/work/run_rules/run_rules.h"
#include "systems/desk/work/run_plan/run_plan.h"

static bool run_plan_job_bound(const run_state *state, const uint8_t job_id[WORK_JOB_ID_BYTES]) {
    if (state == NULL || job_id == NULL) return false;
    return run_job_is_bound(state->bound_valid, state->bound_job_id, job_id);
}

static bool run_plan_step_at(const run_state *state, uint16_t step_index, const work_step **step_out) {
    if (state == NULL || step_out == NULL) return false;
    if (step_index >= state->step_count || step_index >= WORK_STEPS_MAX) return false;
    *step_out = &state->steps[step_index];
    return true;
}

static bool run_plan_bound_type_ready(const run_state *state, const work_step *step) {
    const work_content_field *field = NULL;
    if (state->bound_has_text_blob != 0u) {
        field = run_find_bound_field(state->bound_fields, state->bound_field_count,
                                     run_field_code_for_ref(step->text_ref));
    }
    return field != NULL && field->key_events >= WORK_CONTENT_KEY_EVENTS_MIN && field->length >= WORK_CONTENT_QUOTES_BYTES;
}

static bool run_plan_bound_upload_ready(const run_state *state, const work_step *step) {
    uint8_t slot_idx = run_media_slot_idx(step->text_ref);
    return slot_idx < state->bound_image_count && slot_idx < WORK_CONTENT_IMAGES_MAX;
}

bool run_plan_bound_ready(const run_state *state, const uint8_t job_id[WORK_JOB_ID_BYTES],
                          uint16_t step_index) {
    const work_step *step;
    if (!run_plan_step_at(state, step_index, &step)) return false;
    if (!run_plan_job_bound(state, job_id)) return true;
    if (step->kind == WORK_STEP_TYPE) return run_plan_bound_type_ready(state, step);
    if (step->kind == WORK_STEP_UPLOAD) return run_plan_bound_upload_ready(state, step);
    return true;
}

bool run_plan_step_runnable(const run_state *state, uint16_t step_index) {
    const work_step *step;
    if (!run_plan_step_at(state, step_index, &step)) return false;
    if (!run_step_kind_ok(step->kind)) return false;
    return run_plan_bound_ready(state, state->active_job_id, step_index);
}

bool run_plan_frame_ready(const run_state *state) {
    if (state == NULL) return false;
    if (state->active == 0u || state->step_phase != WORK_PHASE_CAPTURE) return false;
    if (state->step_index >= state->step_count || state->step_index >= WORK_STEPS_MAX) return false;
    return run_step_kind_ok(state->steps[state->step_index].kind);
}

bool run_plan_locate_step(const run_state *state) {
    const work_step *step;
    if (!run_plan_step_at(state, state == NULL ? 0u : state->step_index, &step)) return false;
    if (step->kind != WORK_STEP_MOVE) return false;
    return (step->flags & WORK_STEP_FLAG_LOCATE) != 0u;
}

bool run_plan_locate_frame_ready(const run_state *state) {
    if (state == NULL || state->active == 0u) return false;
    if (state->step_phase != WORK_PHASE_LOCATE) return false;
    return run_plan_locate_step(state);
}

bool run_plan_locate_point_ok(uint16_t point_x, uint16_t point_y) {
    return point_x < WORK_CONTROL_FRAME_WIDTH && point_y < WORK_CONTROL_FRAME_HEIGHT;
}

bool run_plan_submit_step(const run_state *state) {
    if (state == NULL) return false;
    if (state->waiting_readback != 0u) return true;
    if (state->step_phase == WORK_PHASE_NONE || state->step_index >= WORK_STEPS_MAX) return false;
    return (state->steps[state->step_index].flags & WORK_STEP_FLAG_SUBMIT) != 0u;
}

bool run_plan_stop_matches(const run_state *state, const work_run_stop_wanted *event) {
    static const uint8_t zero_id[WORK_JOB_ID_BYTES] = {0};
    if (state == NULL || event == NULL) return false;
    if (event->run_id != 0u && event->run_id != state->run_id) return false;
    if (memcmp(event->job_id, zero_id, WORK_JOB_ID_BYTES) != 0 &&
        memcmp(event->job_id, state->active_job_id, WORK_JOB_ID_BYTES) != 0) {
        return false;
    }
    return true;
}

static bool run_plan_bound_type_field(const run_state *state, const work_step *step,
                                      uint8_t *code_out, const work_content_field **field_out) {
    const work_content_field *field = NULL;
    *code_out = run_field_code_for_ref(step->text_ref);
    if (state->bound_has_text_blob != 0u) {
        field = run_find_bound_field(state->bound_fields, state->bound_field_count, *code_out);
    }
    if (field == NULL || field->key_events < WORK_CONTENT_KEY_EVENTS_MIN || field->length < WORK_CONTENT_QUOTES_BYTES) return false;
    *field_out = field;
    return true;
}

bool run_plan_bound_type(const run_state *state, uint16_t site_id, uint16_t step_index,
                         work_guest_blob_type_wanted *event) {
    const work_step *step;
    const work_content_field *field;
    uint8_t code;
    if (event == NULL) return false;
    if (!run_plan_step_at(state, step_index, &step)) return false;
    if (!run_plan_bound_type_field(state, step, &code, &field)) return false;
    memset(event, 0, sizeof *event);
    memcpy(event->blob_hash, state->bound_text_blob_hash, WORK_HASH_BYTES);
    event->offset = field->offset;
    event->length = field->length;
    event->key_events = field->key_events;
    event->site_id = site_id;
    event->field_code = code;
    return true;
}
