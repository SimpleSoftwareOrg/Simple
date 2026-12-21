#include <string.h>

#include "systems/desk/work/verify/src/verify_glue.h"

uint32_t verify_pack_preview(const work_preview_fields *header, const work_field_ref *refs,
                             unsigned char *buffer, uint32_t buffer_bytes) {
    return verify_rules_pack_preview(header, refs, buffer, buffer_bytes);
}

static void verify_emit_field_ask(const work_preview_fields *header, const work_field_ref *ref, ev_out *out) {
    work_preview_asked asked = {0};
    memcpy(asked.frame_hash, header->frame_hash, sizeof asked.frame_hash);
    memcpy(asked.field_hash, ref->field_hash, sizeof asked.field_hash);
    asked.run_id = header->run_id;
    asked.step_index = header->step_index;
    asked.question_code = WORK_QID_PREVIEW_MATCHES;
    asked.field_code = ref->field_code;
    (void)verify_emit_preview_asked(out, &asked);
}

static void verify_emit_typed_mismatch(const verify_state *state, const work_preview_fields *header,
                                       const uint16_t *pair, ev_out *out) {
    work_preview_ended ended = {0};
    uint32_t checked = (uint32_t)pair[0] + 1u;
    verify_evaluate_gate(state, out, false, false);
    memcpy(ended.frame_hash, header->frame_hash, sizeof ended.frame_hash);
    ended.run_id = state->run_id;
    ended.step_index = header->step_index <= WORK_STEP_INDEX_MAX ? header->step_index : 0u;
    ended.stop_reason = WORK_STOP_PREVIEW_DIFFERS;
    memcpy(&ended.field_code, &pair[1], 1u);
    if (checked > WORK_PREVIEW_FIELDS_MAX) checked = WORK_PREVIEW_FIELDS_MAX;
    memcpy(&ended.fields_checked, &checked, 1u);
    (void)verify_emit_preview_ended(out, &ended);
}

void verify_preview_start(const verify_state *state, const work_preview_fields *header,
                          const unsigned char *tail, ev_out *out) {
    uint16_t pair[2] = {0u, 0u};
    work_field_ref first;
    verify_rules_typed_fields typed = {state->typed_fields, state->typed_field_count};
    if (state->has_typed_fields != 0u && verify_rules_find_typed_diff(header, tail, &typed, pair)) {
        verify_emit_typed_mismatch(state, header, pair, out);
        return;
    }
    memcpy(&first, tail, sizeof first);
    verify_emit_field_ask(header, &first, out);
    verify_wake_after_step(state, out);
}

static void verify_emit_pv_end(const verify_state *state, verify_pv_end_spec spec, ev_out *out) {
    work_preview_ended ended = {0};
    uint32_t checked = (uint32_t)state->preview_index + 1u;
    if (checked > WORK_PREVIEW_FIELDS_MAX) checked = WORK_PREVIEW_FIELDS_MAX;
    memcpy(ended.frame_hash, state->preview_frame_hash, sizeof ended.frame_hash);
    ended.run_id = state->run_id;
    ended.step_index = state->preview_step_index <= WORK_STEP_INDEX_MAX ? state->preview_step_index : 0u;
    ended.passed = spec.passed;
    ended.stop_reason = spec.stop_reason;
    ended.field_code = spec.field_code <= WORK_FIELD_MAX ? spec.field_code : WORK_FIELD_NONE;
    memcpy(&ended.fields_checked, &checked, 1u);
    (void)verify_emit_preview_ended(out, &ended);
}

static bool verify_preview_reply_matches(const verify_state *state, const work_verify_answered *event) {
    if (event->question_code != WORK_QID_PREVIEW_MATCHES) return false;
    return verify_rules_hash_equal(event->frame_hash, state->pending_frame_hash);
}

static void verify_preview_fail_and_gate(const verify_state *state, uint8_t stop_reason,
                                         uint8_t field_code, ev_out *out) {
    verify_pv_end_spec spec = {0u, stop_reason, field_code};
    verify_evaluate_gate(state, out, false, false);
    verify_emit_pv_end(state, spec, out);
}

void verify_preview_timeout(const verify_state *state, ev_out *out) {
    verify_preview_fail_and_gate(state, WORK_STOP_VERIFIER_UNAVAILABLE, state->pending_field_code, out);
}

static void verify_preview_advance(const verify_state *state, ev_out *out) {
    uint32_t next_index = (uint32_t)state->preview_index + 1u;
    if (next_index < state->preview_field_count && next_index < WORK_PREVIEW_FIELDS_MAX) {
        const work_field_ref *ref = &state->preview_refs[next_index];
        work_preview_fields header = {.run_id = state->run_id, .step_index = state->preview_step_index};
        if (ref->field_code < WORK_FIELD_TITLE || ref->field_code > WORK_FIELD_MAX) {
            verify_preview_fail_and_gate(state, WORK_STOP_VERIFIER_UNAVAILABLE, WORK_FIELD_NONE, out);
            return;
        }
        memcpy(header.frame_hash, state->preview_frame_hash, sizeof header.frame_hash);
        verify_emit_field_ask(&header, ref, out);
        verify_wake_after_step(state, out);
        return;
    }
    verify_pv_end_spec spec = {1u, WORK_STOP_NONE, WORK_FIELD_NONE};
    verify_evaluate_gate(state, out, true, false);
    verify_emit_pv_end(state, spec, out);
}

static bool verify_preview_answer_state_ok(const verify_state *state, const work_verify_answered *event) {
    if (event->step_index != state->preview_step_index) return false;
    return state->preview_index < state->preview_field_count &&
           state->preview_index < WORK_PREVIEW_FIELDS_MAX &&
           state->preview_field_count <= WORK_PREVIEW_FIELDS_MAX &&
           state->preview_step_index <= WORK_STEP_INDEX_MAX;
}

static bool verify_preview_code_known(uint8_t answer_code) {
    return answer_code == WORK_VERIFY_YES || answer_code == WORK_VERIFY_NO ||
           answer_code == WORK_VERIFY_REFUSED;
}

void verify_preview_answer(const verify_state *state, const work_verify_answered *event, ev_out *out) {
    uint8_t field_code = state->pending_field_code;
    if (!verify_preview_answer_state_ok(state, event)) {
        verify_emit_reject(out, state->run_id, WORK_REJECT_BAD_ANSWER, event->answer_code);
        return;
    }
    if (!verify_preview_reply_matches(state, event) || !verify_preview_code_known(event->answer_code)) {
        verify_preview_fail_and_gate(state, WORK_STOP_VERIFIER_UNAVAILABLE, field_code, out);
        return;
    }
    if (event->answer_code == WORK_VERIFY_YES) {
        verify_preview_advance(state, out);
        return;
    }
    verify_preview_fail_and_gate(state, event->answer_code == WORK_VERIFY_REFUSED
                                     ? WORK_STOP_VERIFIER_REFUSED : WORK_STOP_PREVIEW_DIFFERS, field_code, out);
}
