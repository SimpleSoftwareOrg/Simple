#include <string.h>

#include "lib/mod/framecheck/catalog/framecheck_catalog.h"
#include "systems/desk/work/verify_client/src/verify_client_internal.h"

static bool verify_client_control_candidate_steps_ok(const unsigned char *bytes, uint16_t count) {
    for (uint16_t index = 0u; index < count; index++) {
        work_control_check record;
        uint32_t offset = WORK_CONTROL_CHECKS_LOADED_BYTES +
                          (uint32_t)index * WORK_CONTROL_CHECK_BYTES;
        memcpy(&record, bytes + offset, sizeof record);
        if (record.step_index >= WORK_STEPS_MAX) return false;
    }
    return true;
}

static void verify_client_control_copy(verify_client_controls *controls,
                                       const work_control_checks_loaded *event, const unsigned char *tail,
                                       uint32_t bytes) {
    uint32_t total = WORK_CONTROL_CHECKS_LOADED_BYTES + bytes;
    memcpy(controls->candidate, event, sizeof *event);
    memcpy(controls->candidate + sizeof *event, tail, bytes);
    if (work_control_checks_valid(controls->candidate, total) &&
        verify_client_control_candidate_steps_ok(controls->candidate, event->record_count)) {
        memcpy(controls->records, controls->candidate + sizeof *event, bytes);
        memcpy(controls->playbook_hash, event->playbook_hash, WORK_HASH_BYTES);
        controls->count = event->record_count;
        controls->valid = 1u;
    } else {
        controls->invalid_count = verify_client_local_bump(controls->invalid_count);
    }
    memset(controls->candidate, 0, sizeof controls->candidate);
}

void verify_client_state_on_control_checks(verify_client_state *state, const ev_head *head,
                                           const work_control_checks_loaded *event, ev_bytes tail) {
    (void)head;
    if (state == NULL) return;
    if (event == NULL || event->record_count == 0u || event->record_count > WORK_CONTROL_CHECKS_MAX ||
        tail.bytes == NULL || tail.len != (uint32_t)event->record_count * WORK_CONTROL_CHECK_BYTES) {
        state->controls.invalid_count = verify_client_local_bump(state->controls.invalid_count);
        return;
    }
    verify_client_control_copy(&state->controls, event, tail.bytes,
                               (uint32_t)event->record_count * WORK_CONTROL_CHECK_BYTES);
}

static bool verify_client_control_run_ok(const verify_client_state *state, const work_verify_asked *event) {
    if (state->controls.valid == 0u || state->run.valid == 0u) return false;
    if (event->question_code != WORK_QID_LOCATE_CONTROL) return false;
    if (event->run_id == WORK_LANDMARK_RUN_ID || event->run_id != state->run.run_id) return false;
    return memcmp(state->run.playbook_hash, state->controls.playbook_hash, WORK_HASH_BYTES) == 0;
}

const work_control_check *verify_client_control_record(const verify_client_state *state,
                                                       const work_verify_asked *event) {
    if (state == NULL || event == NULL) return NULL;
    if (!verify_client_control_run_ok(state, event)) return NULL;
    for (uint16_t index = 0u; index < state->controls.count; index++) {
        if (state->controls.records[index].step_index == event->step_index) {
            return &state->controls.records[index];
        }
    }
    return NULL;
}

static bool verify_client_control_wanted(const work_verify_asked *event, const work_control_check *record,
                                         uint64_t request_num, framecheck_wanted *wanted) {
    if (record->has_crop == 0u) return false;
    memset(wanted, 0, sizeof *wanted);
    wanted->request_num = request_num;
    memcpy(wanted->frame_hash, event->frame_hash, FRAMECHECK_HASH_BYTES);
    memcpy(wanted->ref_hash, record->crop_hash, FRAMECHECK_HASH_BYTES);
    wanted->left = record->left;
    wanted->top = record->top;
    wanted->width = record->width;
    wanted->height = record->height;
    wanted->kind = FRAMECHECK_KIND_CROP;
    wanted->tol_pct = record->tol_pct;
    wanted->delta = record->delta;
    return true;
}

static uint16_t verify_client_control_u16(uint32_t value) {
    uint16_t out = 0u;
    if (value > UINT16_MAX) return 0u;
    memcpy(&out, &value, sizeof out);
    return out;
}

static void verify_client_control_pending_set(verify_client_state *state, const work_verify_asked *event,
                                              const work_control_check *record, uint64_t request) {
    verify_client_pending *pending = &state->pending;
    memset(pending, 0, sizeof *pending);
    memcpy(pending->frame_hash, event->frame_hash, WORK_HASH_BYTES);
    pending->frame_bytes = verify_client_frame_bytes_of(state, event->frame_hash);
    pending->request_num = request;
    pending->run_id = event->run_id;
    pending->step_index = event->step_index;
    pending->question_code = event->question_code;
    pending->question_kind = WORK_QKIND_STEP;
    pending->active = 1u;
    pending->control = 1u;
    pending->label_len = record->label_len;
    memcpy(pending->label, record->label, WORK_CONTROL_LABEL_BYTES);
    pending->point_x = verify_client_control_u16((uint32_t)record->left + (uint32_t)record->width / 2u);
    pending->point_y = verify_client_control_u16((uint32_t)record->top + (uint32_t)record->height / 2u);
    state->frame_request_num = request;
}

static void verify_client_control_emit_no(const work_verify_asked *event, ev_out *out) {
    work_verify_replied replied = {0};
    memcpy(replied.frame_hash, event->frame_hash, WORK_HASH_BYTES);
    replied.run_id = event->run_id;
    replied.step_index = event->step_index;
    replied.question_code = event->question_code;
    replied.answer_code = WORK_VERIFY_NO;
    replied.question_kind = WORK_QKIND_STEP;
    (void)verify_client_emit_replied(out, &replied);
}

void verify_client_control_on_ask(const verify_client_state *state, const ev_view *view,
                                  const work_verify_asked *event, ev_out *out) {
    const work_control_check *record = verify_client_control_record(state, event);
    if (record == NULL) return;
    if (record->has_crop != 0u) {
        framecheck_wanted wanted;
        uint64_t request = 0u;
        if (verify_client_request_next(state, &request) &&
            verify_client_control_wanted(event, record, request, &wanted)) {
            (void)verify_client_emit_framecheck_wanted(out, &wanted);
        }
        return;
    }
    if (record->fallback_qid != WORK_QID_LOCATE_CONTROL) {
        verify_client_control_emit_no(event, out);
        return;
    }
    if (state->codec == NULL || !verify_client_asked_ok(event)) return;
    verify_client_local_emit_model(state, view, event->frame_hash, out);
}

void verify_client_control_on_done(const verify_client_state *state, const framecheck_done *event, ev_out *out) {
    if (event->outcome == FRAMECHECK_MATCH) {
        verify_client_local_emit_replied(&state->pending, WORK_VERIFY_POINT, out);
        return;
    }
    if (state->pending.label_len == 0u) {
        verify_client_local_emit_replied(&state->pending, WORK_VERIFY_NO, out);
        return;
    }
    verify_client_local_emit_model_pending(state, out);
}

void verify_client_control_fold_ask(verify_client_state *state, const work_verify_asked *event) {
    const work_control_check *record = verify_client_control_record(state, event);
    uint64_t request = 0u;
    if (record == NULL) return;
    if (record->has_crop != 0u) {
        if (!verify_client_request_next(state, &request)) return;
        verify_client_local_count_asked(state);
        verify_client_control_pending_set(state, event, record, request);
        return;
    }
    if (record->fallback_qid == WORK_QID_LOCATE_CONTROL) {
        verify_client_local_count_model(state);
        if (state->codec == NULL || !verify_client_asked_ok(event)) return;
        verify_client_item_from_asked(state, event, record);
        return;
    }
    verify_client_local_count_no(state);
}

void verify_client_control_fold_done(verify_client_state *state, const framecheck_done *event) {
    if (event->outcome == FRAMECHECK_MATCH) {
        verify_client_local_count_matched(state);
    } else if (state->pending.label_len != 0u) {
        verify_client_local_count_model(state);
        verify_client_local_to_item(state);
    } else {
        verify_client_local_count_no(state);
    }
    memset(&state->pending, 0, sizeof state->pending);
}
