#include <string.h>

#include "systems/desk/work/screen_rules/screen_rules.h"
#include "systems/desk/work/verify_client/src/verify_client_internal.h"

static bool verify_client_local_bytes_zero(const uint8_t *bytes, uint32_t count) {
    for (uint32_t index = 0u; index < count; index++) {
        if (bytes[index] != 0u) return false;
    }
    return true;
}

uint32_t verify_client_local_bump(uint32_t value) {
    if (value == UINT32_MAX) return value;
    return value + 1u;
}

static void verify_client_screen_invalid(verify_client_checks *checks) {
    checks->invalid_count = verify_client_local_bump(checks->invalid_count);
}

static bool verify_client_screen_payload_ok(const work_screen_checks_loaded *event, ev_bytes tail) {
    if (event == NULL) return false;
    if (event->record_count == 0u || event->record_count > WORK_SCREEN_CHECKS_MAX) return false;
    if (tail.bytes == NULL) return false;
    return tail.len == (uint32_t)event->record_count * WORK_SCREEN_CHECK_BYTES;
}

static void verify_client_screen_copy(verify_client_checks *checks, const work_screen_checks_loaded *event,
                                      const unsigned char *tail, uint32_t bytes) {
    memcpy(checks->candidate, tail, bytes);
    if (screen_rules_valid(event, checks->candidate, event->record_count, WORK_STEPS_MAX)) {
        memcpy(checks->records, checks->candidate, bytes);
        memcpy(checks->playbook_hash, event->playbook_hash, WORK_HASH_BYTES);
        checks->count = event->record_count;
        checks->valid = 1u;
    } else {
        verify_client_screen_invalid(checks);
    }
}

bool verify_client_asked_fields_ok(const work_verify_asked *event) {
    if (event == NULL) return false;
    if (event->step_index > WORK_STEP_INDEX_MAX) return false;
    if (event->question_code > WORK_QID_MAX) return false;
    return verify_client_local_bytes_zero(event->reserved, sizeof event->reserved);
}

bool verify_client_done_ok(const framecheck_done *event) {
    if (event == NULL) return false;
    return verify_client_local_bytes_zero(event->reserved, sizeof event->reserved);
}

bool verify_client_run_started_ok(const work_run_started *event) {
    if (event == NULL) return false;
    if (event->step_count == 0u || event->step_count > WORK_STEPS_MAX) return false;
    if ((event->flags & ~WORK_RUN_FLAG_MASK) != 0u) return false;
    return verify_client_local_bytes_zero(event->reserved, sizeof event->reserved);
}

bool verify_client_request_next(const verify_client_state *state, uint64_t *out_request) {
    if (state == NULL || out_request == NULL) return false;
    if (state->frame_request_num == UINT64_MAX) return false;
    *out_request = state->frame_request_num + 1u;
    return true;
}

void verify_client_local_count_asked(verify_client_state *state) {
    if (state == NULL) return;
    state->run.local_asked = verify_client_local_bump(state->run.local_asked);
}

void verify_client_local_count_matched(verify_client_state *state) {
    if (state == NULL) return;
    state->run.local_matched = verify_client_local_bump(state->run.local_matched);
}

void verify_client_local_count_model(verify_client_state *state) {
    if (state == NULL) return;
    state->run.local_model = verify_client_local_bump(state->run.local_model);
}

void verify_client_local_count_no(verify_client_state *state) {
    if (state == NULL) return;
    state->run.local_no = verify_client_local_bump(state->run.local_no);
}

bool verify_client_local_match(const verify_client_state *state, const work_verify_asked *event,
                               uint16_t *out_position) {
    if (state == NULL || event == NULL || out_position == NULL) return false;
    if (event->run_id == WORK_LANDMARK_RUN_ID) return false;
    if (event->question_code == WORK_QID_READBACK_OUTCOME) return false;
    if (state->checks.valid == 0u || state->run.valid == 0u) return false;
    if (event->run_id != state->run.run_id) return false;
    if (memcmp(state->run.playbook_hash, state->checks.playbook_hash, WORK_HASH_BYTES) != 0) return false;
    return screen_rules_first(state->checks.records, state->checks.count, event->step_index, out_position);
}

bool verify_client_local_path(const verify_client_state *state, const work_verify_asked *event,
                              verify_client_local_target *out_target) {
    if (state == NULL || event == NULL || out_target == NULL) return false;
    if (verify_client_local_match(state, event, &out_target->position)) {
        out_target->screen_step = event->step_index;
        out_target->question_kind = WORK_QKIND_STEP;
        out_target->reserved = 0u;
        return true;
    }
    if (!verify_client_landmark_match(state, event, &out_target->screen_step, &out_target->position)) return false;
    out_target->question_kind = WORK_QKIND_LANDMARK;
    out_target->reserved = 0u;
    return true;
}

bool verify_client_local_next(const verify_client_state *state, uint16_t *out_position) {
    if (state == NULL || out_position == NULL) return false;
    if (state->checks.valid == 0u) return false;
    if (state->pending.record_pos >= state->checks.count) return false;
    if (state->checks.records[state->pending.record_pos].step_index !=
        (uint16_t)state->pending.screen_step_index) return false;
    return screen_rules_next(state->checks.records, state->checks.count, state->pending.record_pos, out_position);
}

uint32_t verify_client_frame_bytes_of(const verify_client_state *state, const uint8_t *hash) {
    if (state->frame.valid == 0u) return 0u;
    if (memcmp(state->frame.hash, hash, WORK_HASH_BYTES) != 0) return 0u;
    return state->frame.bytes;
}

static uint8_t verify_client_pending_screen_step(uint16_t step) {
    uint8_t out = 0u;
    memcpy(&out, &step, sizeof out);
    return out;
}

static void verify_client_pending_set(verify_client_state *state, const work_verify_asked *event,
                                      const verify_client_local_target *target, uint64_t request) {
    memset(&state->pending, 0, sizeof state->pending);
    memcpy(state->pending.frame_hash, event->frame_hash, WORK_HASH_BYTES);
    state->pending.frame_bytes = verify_client_frame_bytes_of(state, event->frame_hash);
    state->pending.request_num = request;
    state->pending.run_id = event->run_id;
    state->pending.step_index = event->step_index;
    state->pending.screen_step_index = verify_client_pending_screen_step(target->screen_step);
    state->pending.record_pos = target->position;
    state->pending.question_code = event->question_code;
    state->pending.question_kind = target->question_kind;
    state->pending.active = 1u;
    state->frame_request_num = request;
}

void verify_client_local_fold_ask(verify_client_state *state, const work_verify_asked *event,
                                  const verify_client_local_target *target) {
    uint64_t request;
    framecheck_wanted wanted;
    if (state == NULL || event == NULL || target == NULL) return;
    if (target->position >= state->checks.count) return;
    if (target->screen_step > WORK_STEP_INDEX_MAX) return;
    if (!verify_client_request_next(state, &request)) return;
    if (!screen_rules_wanted(&state->checks.records[target->position], event->frame_hash, request, &wanted)) return;
    verify_client_pending_set(state, event, target, request);
    if (target->question_kind == WORK_QKIND_STEP) verify_client_local_count_asked(state);
}

bool verify_client_local_emit_ask(const verify_client_state *state, const work_verify_asked *event,
                                  uint16_t position, ev_out *out) {
    uint64_t request;
    framecheck_wanted wanted;
    if (position >= state->checks.count) return false;
    if (!verify_client_request_next(state, &request)) return false;
    if (!screen_rules_wanted(&state->checks.records[position], event->frame_hash, request, &wanted)) return false;
    return verify_client_emit_framecheck_wanted(out, &wanted);
}

void verify_client_item_label(verify_client_item *item, const char *label, uint8_t label_len) {
    if (label_len > WORK_CONTROL_LABEL_BYTES) return;
    item->label_len = label_len;
    memcpy(item->label, label, WORK_CONTROL_LABEL_BYTES);
}

void verify_client_local_to_item(verify_client_state *state) {
    uint16_t slot;
    verify_client_item *item;
    if (state == NULL || state->codec == NULL) return;
    slot = verify_client_slot_free(state);
    if (slot >= VERIFY_CLIENT_QUEUE) return;
    item = &state->items[slot];
    memset(item, 0, sizeof *item);
    memcpy(item->frame_hash, state->pending.frame_hash, WORK_HASH_BYTES);
    item->run_id = state->pending.run_id;
    item->step_index = state->pending.step_index;
    item->question_code = state->pending.question_code;
    item->question_kind = state->pending.question_kind;
    item->field_code = WORK_FIELD_NONE;
    verify_client_item_label(item, state->pending.label, state->pending.label_len);
    item->wait_fresh = 1u;
    item->used = 1u;
}

static uint8_t verify_client_local_action(const verify_client_state *state, const framecheck_done *event,
                                          uint16_t *out_next, bool *out_has_next) {
    uint64_t request;
    bool has_next = verify_client_local_next(state, out_next);
    if (has_next && !verify_client_request_next(state, &request)) has_next = false;
    *out_has_next = has_next;
    return screen_rules_after(event->outcome, has_next, state->pending.question_code);
}

void verify_client_local_emit_replied(const verify_client_pending *pending, uint8_t answer, ev_out *out) {
    work_verify_replied replied = {0};
    memcpy(replied.frame_hash, pending->frame_hash, WORK_HASH_BYTES);
    replied.run_id = pending->run_id;
    replied.step_index = pending->step_index;
    replied.point_x = answer == WORK_VERIFY_POINT ? pending->point_x : 0u;
    replied.point_y = answer == WORK_VERIFY_POINT ? pending->point_y : 0u;
    replied.question_code = pending->question_code;
    replied.answer_code = answer;
    replied.question_kind = pending->question_kind;
    (void)verify_client_emit_replied(out, &replied);
}

static bool verify_client_local_emit_next(const verify_client_state *state, uint16_t position,
                                          ev_out *out) {
    framecheck_wanted wanted;
    uint64_t request;
    if (!verify_client_request_next(state, &request)) return false;
    if (!screen_rules_wanted(&state->checks.records[position], state->pending.frame_hash, request, &wanted)) {
        return false;
    }
    return verify_client_emit_framecheck_wanted(out, &wanted);
}

static void verify_client_local_apply_done(const verify_client_state *state, const framecheck_done *event,
                                           ev_out *out) {
    uint16_t next_pos = 0u;
    bool has_next = false;
    uint8_t action = verify_client_local_action(state, event, &next_pos, &has_next);
    if (action == SCREEN_RULES_PASS) {
        verify_client_local_emit_replied(&state->pending, WORK_VERIFY_YES, out);
    } else if (action == SCREEN_RULES_NEXT_LOCAL && has_next) {
        (void)verify_client_local_emit_next(state, next_pos, out);
    } else if (action == SCREEN_RULES_ASK_MODEL) {
        verify_client_local_emit_model_pending(state, out);
    } else if (action == SCREEN_RULES_ANSWER_NO) {
        verify_client_local_emit_replied(&state->pending, WORK_VERIFY_NO, out);
    }
}

void verify_client_on_framecheck_done(const ev_view *view, const ev_head *head,
                                      const framecheck_done *event, ev_out *out) {
    const verify_client_state *state = verify_client_read_state(view);
    (void)head;
    if (state == NULL || !verify_client_done_ok(event)) return;
    if (state->pending.active == 0u || event->request_num != state->pending.request_num) return;
    if (state->pending.control != 0u) {
        verify_client_control_on_done(state, event, out);
        return;
    }
    verify_client_local_apply_done(state, event, out);
}

static void verify_client_local_fold_end(verify_client_state *state, uint8_t action) {
    uint8_t question_kind = state->pending.question_kind;
    if (question_kind == WORK_QKIND_STEP && action == SCREEN_RULES_PASS) {
        verify_client_local_count_matched(state);
    } else if (action == SCREEN_RULES_ASK_MODEL) {
        if (question_kind == WORK_QKIND_STEP) verify_client_local_count_model(state);
        verify_client_local_to_item(state);
    } else if (question_kind == WORK_QKIND_STEP && action == SCREEN_RULES_ANSWER_NO) {
        verify_client_local_count_no(state);
    }
    memset(&state->pending, 0, sizeof state->pending);
}

static void verify_client_local_state_apply_done(verify_client_state *state, const framecheck_done *event) {
    uint16_t next_pos = 0u;
    bool has_next = false;
    uint8_t action = verify_client_local_action(state, event, &next_pos, &has_next);
    if (action == SCREEN_RULES_NEXT_LOCAL && has_next) {
        state->pending.record_pos = next_pos;
        state->pending.request_num = state->frame_request_num + 1u;
        state->frame_request_num = state->pending.request_num;
        if (state->pending.question_kind == WORK_QKIND_STEP) verify_client_local_count_asked(state);
        return;
    }
    verify_client_local_fold_end(state, action);
}

void verify_client_state_on_framecheck_done(verify_client_state *state, const ev_head *head,
                                            const framecheck_done *event) {
    (void)head;
    if (state == NULL || !verify_client_done_ok(event)) return;
    if (state->pending.active == 0u || event->request_num != state->pending.request_num) return;
    if (state->pending.control != 0u) {
        verify_client_control_fold_done(state, event);
        return;
    }
    verify_client_local_state_apply_done(state, event);
}

void verify_client_state_on_screen_checks(verify_client_state *state, const ev_head *head,
                                          const work_screen_checks_loaded *event, ev_bytes tail) {
    verify_client_checks *checks;
    uint32_t bytes;
    (void)head;
    if (state == NULL) return;
    checks = &state->checks;
    if (!verify_client_screen_payload_ok(event, tail)) {
        verify_client_screen_invalid(checks);
        return;
    }
    bytes = (uint32_t)event->record_count * WORK_SCREEN_CHECK_BYTES;
    verify_client_screen_copy(checks, event, tail.bytes, bytes);
    memset(checks->candidate, 0, sizeof checks->candidate);
}

void verify_client_state_on_run_started(verify_client_state *state, const ev_head *head,
                                        const work_run_started *event) {
    (void)head;
    if (state == NULL || !verify_client_run_started_ok(event)) return;
    memcpy(state->run.playbook_hash, event->playbook_hash, WORK_HASH_BYTES);
    state->run.run_id = event->run_id;
    state->run.local_asked = 0u;
    state->run.local_matched = 0u;
    state->run.local_model = 0u;
    state->run.local_no = 0u;
    state->run.valid = 1u;
    memset(&state->pending, 0, sizeof state->pending);
    verify_client_landmark_request_clear(state);
}

void verify_client_state_on_screen_frame(verify_client_state *state, const ev_head *head,
                                         const work_guest_screen_frame *event) {
    (void)head;
    if (state == NULL || event == NULL) return;
    if (event->byte_len == 0u || event->byte_len > VERIFY_CLIENT_FRAME_MAX) return;
    if (!verify_client_local_bytes_zero(event->reserved, sizeof event->reserved)) return;
    memcpy(state->frame.hash, event->hash, WORK_HASH_BYTES);
    state->frame.bytes = event->byte_len;
    state->frame.valid = 1u;
    verify_client_landmark_screen_frame(state, event);
}
