#include <string.h>

#include "systems/desk/work/verify/src/verify_glue.h"

static void verify_fold_playbook_masks(verify_state *state, const unsigned char *tail, uint16_t count) {
    uint16_t index;
    work_step step;
    state->preview_mask = 0u;
    state->submit_mask = 0u;
    for (index = 0; index < count; index++) {
        memcpy(&step, tail + (uint32_t)index * WORK_STEP_BYTES, sizeof step);
        if ((step.flags & WORK_STEP_FLAG_PREVIEW) != 0u) state->preview_mask |= (UINT64_C(1) << index);
        if ((step.flags & WORK_STEP_FLAG_SUBMIT) != 0u) state->submit_mask |= (UINT64_C(1) << index);
    }
}

void verify_state_on_playbook(verify_state *state, const ev_head *head, const work_playbook_loaded *event,
                              ev_bytes tail) {
    (void)head;
    if (state->active != 0u) return;
    if (event->step_count == 0u || event->step_count > WORK_STEPS_MAX) return;
    if (tail.bytes == NULL || tail.len != (uint32_t)event->step_count * WORK_STEP_BYTES) return;
    memcpy(state->playbook_hash, event->playbook_hash, sizeof state->playbook_hash);
    state->step_count = event->step_count;
    state->gate_step = event->gate_step;
    verify_fold_playbook_masks(state, tail.bytes, event->step_count);
    state->has_playbook = 1u;
}

void verify_state_on_readback_loaded(verify_state *state, const ev_head *head, const work_readback_loaded *event,
                                     ev_bytes tail) {
    uint16_t index;
    (void)head;
    if (!verify_rules_readback_header_ok(event, tail.len)) return;
    if (!verify_rules_readback_tail_ok(tail.bytes, tail.len, event->step_count)) return;
    state->readback_step_count = event->step_count;
    state->readback_address_step = event->address_step;
    state->readback_max_tries = verify_rules_effective_max_tries(event->max_tries);
    state->readback_spacing_ticks = verify_rules_effective_spacing(event->spacing_ticks);
    for (index = 0; index < event->step_count; index++) {
        memcpy(&state->readback_steps[index], tail.bytes + (uint32_t)index * WORK_STEP_BYTES,
               sizeof state->readback_steps[index]);
    }
    state->has_readback = 1u;
}

static void verify_reset_gate_fields(verify_state *state) {
    state->gate_state = VERIFY_GATE_CLOSED; state->gate_open = 0u; state->gate_opened_once = 0u;
    state->gate_decided = 0u; state->gate_used = 0u; state->gate_refuse_reason = 0u; state->readback_started_for_run = 0u;
}

static void verify_reset_run_fields(verify_state *state) {
    state->has_typed_hash = 0u; state->has_typed_fields = 0u; state->typed_field_count = 0u; state->lock_since_preview = 0u;
    state->preview_phase = VERIFY_PV_NONE; state->preview_passed = 0u; state->preview_field_count = 0u; state->preview_index = 0u;
    state->preview_failed_field = WORK_FIELD_NONE; state->waiting_verify = 0u; state->verify_wait_ticks = 0u; state->verify_wait_fresh = 0u;
    state->pending_qid = WORK_QID_NONE; state->pending_field_code = WORK_FIELD_NONE;
    verify_reset_gate_fields(state);
    memset(state->preview_results, 0, sizeof state->preview_results);
    memset(state->typed_content_hash, 0, sizeof state->typed_content_hash);
}

void verify_state_on_run_started(verify_state *state, const ev_head *head, const work_run_started *event) {
    (void)head;
    if (event->step_count == 0u || event->step_count > WORK_STEPS_MAX || (event->flags & ~WORK_RUN_FLAG_MASK) != 0u) return;
    memcpy(state->active_job_id, event->job_id, sizeof state->active_job_id);
    memcpy(state->active_pub_id, event->pub_id, sizeof state->active_pub_id);
    memcpy(state->playbook_hash, event->playbook_hash, sizeof state->playbook_hash);
    memcpy(state->content_hash, event->content_hash, sizeof state->content_hash);
    state->run_id = event->run_id; state->site_id = event->site_id; state->run_flags = event->flags; state->active = 1u;
    verify_reset_run_fields(state);
}

void verify_state_on_typed_content(verify_state *state, const ev_head *head, const work_typed_content *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) return;
    if (event->step_index > WORK_STEP_INDEX_MAX) return;
    memcpy(state->typed_content_hash, event->content_hash, sizeof state->typed_content_hash);
    state->has_typed_hash = 1u;
}

void verify_state_on_typed_fields(verify_state *state, const ev_head *head, const work_typed_fields *event,
                                  ev_bytes tail) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) return;
    if (!verify_rules_typed_fields_ok(event, tail.bytes, tail.len)) return;
    for (uint16_t index = 0; index < event->field_count; index++) {
        memcpy(&state->typed_fields[index], tail.bytes + (uint32_t)index * WORK_TYPED_FIELD_BYTES,
               sizeof state->typed_fields[index]);
    }
    state->typed_field_count = event->field_count;
    state->has_typed_fields = 1u;
}

static void verify_store_preview_refs(verify_state *state, const work_preview_fields *event, const unsigned char *tail) {
    uint16_t index;
    memcpy(state->preview_frame_hash, event->frame_hash, sizeof state->preview_frame_hash);
    memcpy(state->last_frame_hash, event->frame_hash, sizeof state->last_frame_hash);
    state->has_frame = 1u;
    state->preview_step_index = event->step_index;
    state->preview_field_count = event->field_count;
    state->preview_index = 0u;
    state->preview_passed = 0u;
    state->preview_failed_field = WORK_FIELD_NONE;
    state->preview_phase = VERIFY_PV_ASKING;
    state->lock_since_preview = state->console_locked != 0u ? 1u : 0u;
    memset(state->preview_results, 0, sizeof state->preview_results);
    for (index = 0; index < event->field_count; index++) {
        memcpy(&state->preview_refs[index], tail + (uint32_t)index * WORK_FIELD_REF_BYTES,
               sizeof state->preview_refs[index]);
    }
}

static bool verify_preview_accepts(const verify_state *state, const work_preview_fields *event, ev_bytes tail) {
    if (state->active == 0u || event->run_id != state->run_id) return false;
    if (state->preview_phase == VERIFY_PV_ASKING || state->gate_used != 0u) return false;
    if (!verify_rules_preview_header_ok(event, tail.len)) return false;
    return verify_rules_preview_tail_ok(tail.bytes, tail.len, event->field_count);
}

void verify_state_on_preview_fields(verify_state *state, const ev_head *head, const work_preview_fields *event,
                                    ev_bytes tail) {
    uint16_t pair[2] = {0u, 0u};
    (void)head;
    if (!verify_preview_accepts(state, event, tail)) return;
    verify_rules_typed_fields typed = {state->typed_fields, state->typed_field_count};
    if (state->has_playbook != 0u && event->step_index >= state->step_count) return;
    if (state->has_typed_fields != 0u && verify_rules_find_typed_diff(event, tail.bytes, &typed, pair)) return;
    verify_store_preview_refs(state, event, tail.bytes);
}

void verify_state_on_preview_asked(verify_state *state, const ev_head *head, const work_preview_asked *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) return;
    memcpy(state->pending_frame_hash, event->frame_hash, sizeof state->pending_frame_hash);
    state->pending_step = event->step_index;
    state->pending_qid = event->question_code;
    state->pending_field_code = event->field_code;
    state->waiting_verify = 1u;
    state->verify_wait_ticks = 0u;
    state->verify_wait_fresh = 1u;
}

void verify_state_on_preview_ended(verify_state *state, const ev_head *head, const work_preview_ended *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) return;
    state->preview_passed = event->passed != 0u ? 1u : 0u;
    state->preview_phase = event->passed != 0u ? VERIFY_PV_PASSED : VERIFY_PV_FAILED;
    state->preview_failed_field = event->field_code;
    state->waiting_verify = 0u;
    state->verify_wait_ticks = 0u;
    state->verify_wait_fresh = 0u;
}

void verify_state_on_gate_opened(verify_state *state, const ev_head *head, const work_gate_opened *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) return;
    state->gate_open = 1u;
    state->gate_opened_once = 1u;
    state->gate_decided = 1u;
    state->gate_refuse_reason = 0u;
    state->gate_state = VERIFY_GATE_OPEN;
}

void verify_state_on_gate_refused(verify_state *state, const ev_head *head, const work_gate_refused *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) return;
    state->gate_open = 0u;
    state->gate_decided = 1u;
    state->gate_refuse_reason = event->reason;
    state->gate_state = state->gate_used != 0u ? VERIFY_GATE_USED : VERIFY_GATE_REFUSED;
}

void verify_state_on_gate_result(verify_state *state, const ev_head *head, const work_gate_result *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) return;
    if (event->result == WORK_GATE_RES_WAITS_PERSON) state->gate_state = VERIFY_GATE_WAITS_PERSON;
    if (event->result == WORK_GATE_RES_DONE_DRY) state->gate_state = VERIFY_GATE_DONE_DRY;
}

void verify_state_on_step_started(verify_state *state, const ev_head *head, const work_step_started *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) return;
    if (event->phase == WORK_PHASE_ACT && verify_rules_step_in_mask(state->submit_mask, event->step_index)) {
        state->gate_used = 1u;
    }
}

void verify_state_on_run_ended(verify_state *state, const ev_head *head, const work_run_ended *event) {
    (void)head;
    if (event->run_id != state->run_id) return;
    if (state->console_locked != 0u && state->readback_started_for_run == 0u &&
        state->has_readback != 0u && state->readback_step_count > 0u &&
        (event->result == WORK_RESULT_UNKNOWN || event->next_action == WORK_NEXT_READBACK)) {
        verify_fold_defer_from_active(state, WORK_RB_TRIGGER_UNKNOWN);
    }
    state->active = 0u;
    state->waiting_verify = 0u;
    state->verify_wait_ticks = 0u;
    state->verify_wait_fresh = 0u;
}

void verify_state_on_verify_asked(verify_state *state, const ev_head *head, const work_verify_asked *event) {
    (void)head;
    if (event->run_id == WORK_LANDMARK_RUN_ID || state->readback_phase != VERIFY_RB_WAIT_VERIFY || event->run_id != state->readback_run_id) return;
    memcpy(state->pending_frame_hash, event->frame_hash, sizeof state->pending_frame_hash);
    state->pending_step = event->step_index;
    state->pending_qid = event->question_code;
    state->waiting_verify = 1u;
    state->verify_wait_ticks = 0u;
    state->verify_wait_fresh = 1u;
}

static void verify_fold_pv_answer(verify_state *state, const work_verify_answered *event) {
    uint8_t field_code = state->pending_field_code;
    bool valid = event->question_code == WORK_QID_PREVIEW_MATCHES &&
                 verify_rules_hash_equal(event->frame_hash, state->pending_frame_hash);
    state->waiting_verify = 0u;
    if (field_code < WORK_FIELD_TITLE || field_code > WORK_FIELD_MAX) return;
    state->preview_results[field_code] = WORK_VERIFY_UNAVAILABLE;
    if (!valid) return;
    if (event->answer_code == WORK_VERIFY_YES) {
        state->preview_results[field_code] = WORK_VERIFY_YES;
        if (state->preview_index < WORK_PREVIEW_FIELDS_MAX) state->preview_index += 1u;
        return;
    }
    if (event->answer_code == WORK_VERIFY_NO) state->preview_results[field_code] = WORK_VERIFY_NO;
    else if (event->answer_code == WORK_VERIFY_REFUSED) state->preview_results[field_code] = WORK_VERIFY_REFUSED;
}

static void verify_fold_rb_answer(verify_state *state, const work_verify_answered *event) {
    state->waiting_verify = 0u;
    state->verify_wait_ticks = 0u;
    state->verify_wait_fresh = 0u;
    if (event->question_code != WORK_QID_READBACK_OUTCOME) return;
    if (!verify_rules_hash_equal(event->frame_hash, state->pending_frame_hash)) return;
    if (event->answer_code == WORK_VERIFY_ABSENT &&
        state->readback_tries < verify_rules_effective_max_tries(state->readback_max_tries)) {
        state->readback_phase = VERIFY_RB_WAIT_RETRY;
        state->readback_wait_ticks = 0u;
        state->rb_wait_fresh = 1u;
    }
}

void verify_state_on_verify_answered(verify_state *state, const ev_head *head, const work_verify_answered *event) {
    (void)head;
    if (event->run_id != WORK_LANDMARK_RUN_ID && state->preview_phase == VERIFY_PV_ASKING && state->active != 0u && event->run_id == state->run_id &&
        event->step_index == state->preview_step_index) {
        verify_fold_pv_answer(state, event);
        return;
    }
    if (event->run_id != WORK_LANDMARK_RUN_ID && state->readback_phase == VERIFY_RB_WAIT_VERIFY &&
        event->run_id == state->readback_run_id) {
        verify_fold_rb_answer(state, event);
    }
}

void verify_state_on_verify_replied(verify_state *state, const ev_head *head, const work_verify_replied *event) {
    work_verify_answered answered = {0}; (void)head;
    if (verify_rules_question_ignored(event->question_kind)) return;
    memcpy(answered.frame_hash, event->frame_hash, sizeof answered.frame_hash);
    answered.run_id = event->run_id;
    answered.step_index = event->step_index;
    answered.question_code = event->question_code;
    answered.answer_code = event->answer_code;
    if (event->question_kind == WORK_QKIND_PREVIEW && state->preview_phase == VERIFY_PV_ASKING &&
        state->active != 0u && event->run_id == state->run_id && event->step_index == state->preview_step_index) {
        verify_fold_pv_answer(state, &answered);
        return;
    }
    if (event->question_kind == WORK_QKIND_READBACK && state->readback_phase == VERIFY_RB_WAIT_VERIFY &&
        event->run_id == state->readback_run_id) {
        verify_fold_rb_answer(state, &answered);
    }
}

void verify_state_on_readback_started(verify_state *state, const ev_head *head, const work_readback_started *event) {
    (void)head;
    if (event->try_index == 0u || event->try_index > WORK_READBACK_TRIES_MAX) return;
    memcpy(state->readback_job_id, event->job_id, sizeof state->readback_job_id);
    memcpy(state->readback_pub_id, event->pub_id, sizeof state->readback_pub_id);
    state->readback_run_id = event->run_id;
    state->readback_tries = event->try_index;
    state->readback_max_tries = verify_rules_effective_max_tries(event->max_tries);
    state->readback_trigger = event->trigger;
    state->readback_step_index = 0u;
    state->readback_wait_ticks = 0u;
    state->readback_url_len = 0u;
    state->readback_result = 0u;
    state->readback_stop_reason = 0u;
    state->readback_started_for_run = 1u;
    state->readback_phase = state->readback_step_count > 0u && state->readback_steps[0].kind == WORK_STEP_WAIT
                                ? VERIFY_RB_WAIT_FRAME
                                : VERIFY_RB_WALKING;
}

void verify_state_on_readback_address(verify_state *state, const ev_head *head, const work_readback_address *event,
                                      ev_bytes tail) {
    (void)head;
    if (state->readback_phase < VERIFY_RB_WALKING || state->readback_phase > VERIFY_RB_WAIT_VERIFY) return;
    if (event->run_id != state->readback_run_id) return;
    if (event->url_bytes > WORK_READBACK_URL_MAX || tail.len != event->url_bytes) return;
    if (event->url_bytes > 0u && tail.bytes != NULL) memcpy(state->readback_url, tail.bytes, event->url_bytes);
    state->readback_url_len = event->url_bytes;
}

void verify_state_on_readback_ended(verify_state *state, const ev_head *head, const work_readback_ended *event,
                                    ev_bytes tail) {
    (void)head;
    if (event->result != WORK_RB_RES_LIVE && event->result != WORK_RB_RES_UNKNOWN) return;
    memcpy(state->readback_frame_hash, event->frame_hash, sizeof state->readback_frame_hash);
    state->readback_result = event->result;
    state->readback_stop_reason = event->stop_reason;
    state->readback_tries = event->tries_done;
    state->readback_started_for_run = 1u;
    state->waiting_verify = 0u;
    state->verify_wait_ticks = 0u;
    state->verify_wait_fresh = 0u;
    state->rb_wait_fresh = 0u;
    state->readback_phase = event->result == WORK_RB_RES_LIVE ? VERIFY_RB_LIVE : VERIFY_RB_UNKNOWN;
    if (event->url_bytes <= WORK_READBACK_URL_MAX && tail.len == event->url_bytes) {
        if (event->url_bytes > 0u && tail.bytes != NULL) memcpy(state->readback_url, tail.bytes, event->url_bytes);
        state->readback_url_len = event->url_bytes;
    }
}

void verify_state_on_tick(verify_state *state, const ev_head *head, const work_tick *event) {
    (void)head;
    verify_fold_tick(state, event->count, event->count);
}

void verify_state_on_screen_frame(verify_state *state, const ev_head *head, const work_guest_screen_frame *event) {
    (void)head; if (event->step_num == (uint32_t)GUEST_SCREEN_LANDMARK_STEP) return;
    memcpy(state->last_frame_hash, event->hash, sizeof state->last_frame_hash);
    state->has_frame = 1u;
    if (state->readback_phase != VERIFY_RB_WAIT_FRAME) return;
    memcpy(state->readback_frame_hash, event->hash, sizeof state->readback_frame_hash);
    if (state->readback_step_count == 0u || state->readback_step_count > WORK_READBACK_STEPS_MAX) return;
    if (state->readback_step_index >= state->readback_step_count) return;
    if ((uint32_t)state->readback_step_index + 1u < state->readback_step_count) {
        uint16_t next_index = state->readback_step_index;
        next_index += 1u;
        state->readback_step_index = next_index;
        state->readback_phase = state->readback_steps[next_index].kind == WORK_STEP_WAIT
                                    ? VERIFY_RB_WAIT_FRAME
                                    : VERIFY_RB_WALKING;
        return;
    }
    state->readback_phase = VERIFY_RB_WAIT_VERIFY;
}

void verify_state_on_console_locked(verify_state *state, const ev_head *head, const work_guest_console_locked *event) {
    (void)head;
    (void)event;
    state->console_locked = 1u;
    if (state->preview_phase != VERIFY_PV_NONE) state->lock_since_preview = 1u;
}

void verify_state_on_console_unlocked(verify_state *state, const ev_head *head, const guest_console_unlocked *event) {
    (void)head;
    (void)event;
    state->console_locked = 0u;
}
