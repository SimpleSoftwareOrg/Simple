#include <string.h>

#include "systems/desk/work/verify/src/verify_glue.h"

static bool verify_field_ref_valid(const work_field_ref *ref) {
    uint32_t index;
    if (ref->field_code < WORK_FIELD_TITLE || ref->field_code > WORK_FIELD_MAX) return false;
    for (index = 0; index < 7u; index++) {
        if (ref->reserved[index] != 0u) return false;
    }
    return true;
}

bool verify_preview_header_ok(const work_preview_fields *header, uint32_t tail_bytes) {
    uint32_t expected;
    if (header == NULL || header->step_index > WORK_STEP_INDEX_MAX) return false;
    if (header->field_count == 0u || header->field_count > WORK_PREVIEW_FIELDS_MAX) return false;
    expected = (uint32_t)header->field_count * WORK_FIELD_REF_BYTES;
    return tail_bytes == expected;
}

bool verify_preview_refs_ok(const work_field_ref *refs, uint16_t count) {
    uint32_t seen = 0u;
    uint16_t index;
    if (refs == NULL || count == 0u || count > WORK_PREVIEW_FIELDS_MAX) return false;
    for (index = 0; index < count; index++) {
        uint32_t bit;
        if (!verify_field_ref_valid(&refs[index])) return false;
        bit = UINT32_C(1) << refs[index].field_code;
        if ((seen & bit) != 0u) return false;
        seen |= bit;
    }
    return true;
}

bool verify_preview_tail_ok(const unsigned char *tail, uint32_t tail_bytes, uint16_t count) {
    uint32_t seen = 0u;
    uint16_t index;
    work_field_ref ref;
    if (tail == NULL || count == 0u || count > WORK_PREVIEW_FIELDS_MAX) return false;
    if (tail_bytes != (uint32_t)count * WORK_FIELD_REF_BYTES) return false;
    for (index = 0; index < count; index++) {
        uint32_t bit;
        memcpy(&ref, tail + (uint32_t)index * WORK_FIELD_REF_BYTES, sizeof ref);
        if (!verify_field_ref_valid(&ref)) return false;
        bit = UINT32_C(1) << ref.field_code;
        if ((seen & bit) != 0u) return false;
        seen |= bit;
    }
    return true;
}

uint32_t verify_pack_preview(const work_preview_fields *header, const work_field_ref *refs,
                             unsigned char *buffer, uint32_t buffer_bytes) {
    uint32_t tail_bytes;
    uint32_t total;
    if (header == NULL || buffer == NULL || !verify_preview_refs_ok(refs, header->field_count)) return 0u;
    tail_bytes = (uint32_t)header->field_count * WORK_FIELD_REF_BYTES;
    total = WORK_PREVIEW_FIELDS_BYTES + tail_bytes;
    if (total > buffer_bytes || header->step_index > WORK_STEP_INDEX_MAX) return 0u;
    memcpy(buffer, header, WORK_PREVIEW_FIELDS_BYTES);
    memcpy(buffer + WORK_PREVIEW_FIELDS_BYTES, refs, tail_bytes);
    return total;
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

void verify_preview_start(const verify_state *state, const work_preview_fields *header,
                          const unsigned char *tail, ev_out *out) {
    work_field_ref first;
    (void)state;
    memcpy(&first, tail, sizeof first);
    verify_emit_field_ask(header, &first, out);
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
    return verify_hash_equal(event->frame_hash, state->pending_frame_hash);
}

static void verify_preview_fail_and_gate(const verify_state *state, uint8_t stop_reason,
                                         uint8_t field_code, ev_out *out) {
    verify_pv_end_spec spec = {0u, stop_reason, field_code};
    verify_emit_pv_end(state, spec, out);
    verify_evaluate_gate(state, out, false, false);
}

static void verify_preview_advance(const verify_state *state, ev_out *out) {
    uint16_t next_index = state->preview_index;
    next_index += 1u;
    if (next_index < state->preview_field_count && next_index < WORK_PREVIEW_FIELDS_MAX) {
        const work_field_ref *ref = &state->preview_refs[next_index];
        work_preview_fields header = {0};
        if (ref->field_code < WORK_FIELD_TITLE || ref->field_code > WORK_FIELD_MAX) {
            verify_preview_fail_and_gate(state, WORK_STOP_VERIFIER_UNAVAILABLE, WORK_FIELD_NONE, out);
            return;
        }
        memcpy(header.frame_hash, state->preview_frame_hash, sizeof header.frame_hash);
        header.run_id = state->run_id;
        header.step_index = state->preview_step_index;
        verify_emit_field_ask(&header, ref, out);
        return;
    }
    verify_pv_end_spec spec = {1u, WORK_STOP_NONE, WORK_FIELD_NONE};
    verify_emit_pv_end(state, spec, out);
    verify_evaluate_gate(state, out, true, false);
}

void verify_preview_answer(const verify_state *state, const work_verify_answered *event, ev_out *out) {
    uint8_t field_code = state->pending_field_code;
    if (event->step_index != state->preview_step_index || state->preview_index >= state->preview_field_count ||
        state->preview_index >= WORK_PREVIEW_FIELDS_MAX || state->preview_field_count > WORK_PREVIEW_FIELDS_MAX ||
        state->preview_step_index > WORK_STEP_INDEX_MAX) {
        verify_emit_reject(out, state->run_id, WORK_REJECT_BAD_ANSWER, event->answer_code);
        return;
    }
    if (!verify_preview_reply_matches(state, event) ||
        (event->answer_code != WORK_VERIFY_YES && event->answer_code != WORK_VERIFY_NO)) {
        verify_preview_fail_and_gate(state, WORK_STOP_VERIFIER_UNAVAILABLE, field_code, out);
        return;
    }
    if (event->answer_code == WORK_VERIFY_NO) {
        verify_preview_fail_and_gate(state, WORK_STOP_PREVIEW_DIFFERS, field_code, out);
        return;
    }
    verify_preview_advance(state, out);
}
