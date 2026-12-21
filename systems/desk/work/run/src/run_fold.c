#include <string.h>

#include "systems/desk/work/run/src/run_glue.h"

bool run_step_kind_ok(uint8_t kind) {
    return kind >= WORK_STEP_MOVE && kind <= WORK_STEP_MAX;
}

static bool run_step_valid(const run_step *step) {
    if (!run_step_kind_ok(step->kind)) return false;
    if (step->question_code > WORK_QID_MAX) return false;
    if (step->reserved[0] != 0 || step->reserved[1] != 0 || step->reserved[2] != 0) return false;
    return true;
}

bool run_playbook_header_ok(const work_playbook_loaded *header, uint32_t tail_bytes) {
    uint32_t expected;
    if (header == NULL || header->step_count == 0 || header->step_count > WORK_STEPS_MAX) return false;
    if (header->gate_step >= header->step_count) return false;
    expected = (uint32_t)header->step_count * WORK_STEP_BYTES;
    return tail_bytes == expected;
}

bool run_steps_array_ok(const run_step *steps, uint16_t count) {
    uint16_t index;
    if (steps == NULL || count == 0 || count > WORK_STEPS_MAX) return false;
    for (index = 0; index < count; index++) {
        if (!run_step_valid(&steps[index])) return false;
    }
    return true;
}

bool run_tail_steps_ok(const unsigned char *tail, uint32_t tail_bytes, uint16_t count) {
    uint16_t index;
    run_step step;
    if (tail == NULL || tail_bytes != (uint32_t)count * WORK_STEP_BYTES) return false;
    for (index = 0; index < count; index++) {
        memcpy(&step, tail + (uint32_t)index * WORK_STEP_BYTES, sizeof step);
        if (!run_step_valid(&step)) return false;
    }
    return true;
}

bool run_step_is_gate(const run_state *state, uint16_t step_index) {
    if (step_index >= state->step_count || step_index >= RUN_MAX_STEPS) return false;
    if ((state->steps[step_index].flags & WORK_STEP_FLAG_SUBMIT) != 0u) return true;
    return step_index == state->gate_step && (state->steps[step_index].flags & WORK_STEP_FLAG_SUBMIT) != 0u;
}

uint32_t run_effective_step_cap(const run_state *state) {
    if (state->step_cap == 0u || state->step_cap > RUN_MAX_STEPS) return RUN_MAX_STEPS;
    return state->step_cap;
}

uint32_t run_add_ticks_sat(uint32_t base, uint32_t delta) {
    if (UINT32_MAX - base < delta) return UINT32_MAX;
    return base + delta;
}

uint8_t run_step_question(const run_step *step) {
    if (step->question_code >= WORK_QID_SESSION_ALIVE && step->question_code <= WORK_QID_MAX) {
        return step->question_code;
    }
    if ((step->flags & WORK_STEP_FLAG_LANDMARK) != 0u) return WORK_QID_SESSION_ALIVE;
    if ((step->flags & WORK_STEP_FLAG_PREVIEW) != 0u) return WORK_QID_PREVIEW_MATCHES;
    if ((step->flags & WORK_STEP_FLAG_SUBMIT) != 0u) return WORK_QID_SUBMIT_READY;
    return WORK_QID_SCREEN_MATCHES;
}

static void run_fold_playbook_copy(run_state *state, const work_playbook_loaded *header,
                                   const unsigned char *tail) {
    uint16_t index;
    memcpy(state->playbook_hash, header->playbook_hash, sizeof state->playbook_hash);
    state->wait_budget_ticks = header->wait_budget_ticks;
    state->step_cap = header->step_cap;
    state->step_count = header->step_count;
    state->gate_step = header->gate_step;
    for (index = 0; index < header->step_count; index++) {
        memcpy(&state->steps[index], tail + (uint32_t)index * WORK_STEP_BYTES, sizeof state->steps[index]);
    }
    memset(state->step_mods, 0, sizeof state->step_mods);
    state->has_playbook = 1;
}

void run_state_on_playbook(run_state *state, const ev_head *head, const work_playbook_loaded *event, ev_bytes tail) {
    (void)head;
    if (state->active != 0u) return;
    if (!run_playbook_header_ok(event, tail.len)) return;
    if (!run_tail_steps_ok(tail.bytes, tail.len, event->step_count)) return;
    run_fold_playbook_copy(state, event, tail.bytes);
}

static void run_reset_active_counters(run_state *state) {
    state->step_index = 0;
    state->step_phase = WORK_PHASE_NONE;
    state->steps_taken = 0;
    state->step_attempts = 0;
    state->step_wait_ticks = 0;
    state->total_wait_ticks = 0;
    state->gate_open = 0;
    state->gate_refused_flag = 0;
    state->waiting_verify = 0;
    state->verify_asked_pending = 0;
    state->verify_wait_ticks = 0;
    state->verify_wait_fresh = 0;
    state->step_wait_fresh = 0;
    state->input_done = 0;
    state->waiting_readback = 0;
    state->verify_question = WORK_QID_NONE;
}

void run_state_on_run_started(run_state *state, const ev_head *head, const work_run_started *event) {
    (void)head;
    if (event->step_count == 0u || event->step_count > RUN_MAX_STEPS) return;
    if ((event->flags & ~WORK_RUN_FLAG_MASK) != 0u) return;
    memcpy(state->active_job_id, event->job_id, sizeof state->active_job_id);
    memcpy(state->active_pub_id, event->pub_id, sizeof state->active_pub_id);
    memcpy(state->active_playbook_hash, event->playbook_hash, sizeof state->active_playbook_hash);
    memcpy(state->active_content_hash, event->content_hash, sizeof state->active_content_hash);
    if (state->bound_valid != 0u && memcmp(state->bound_job_id, event->job_id, WORK_JOB_ID_BYTES) != 0) {
        state->bound_valid = 0u;
    }
    state->run_id = event->run_id;
    state->active_site_id = event->site_id;
    state->active_flags = event->flags;
    state->active = 1;
    state->run_phase = RUN_STATE_RUNNING;
    state->last_stop_detail = 0;
    run_reset_active_counters(state);
}

static void run_bump_steps_taken(run_state *state, uint16_t step_index) {
    if (state->step_phase != WORK_PHASE_NONE && step_index == state->step_index) return;
    if (state->steps_taken < UINT32_MAX) state->steps_taken += 1u;
}

void run_state_on_step_started(run_state *state, const ev_head *head, const work_step_started *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) return;
    if (event->step_index >= RUN_MAX_STEPS || event->phase < WORK_PHASE_ACT || event->phase > WORK_PHASE_MAX) return;
    run_bump_steps_taken(state, event->step_index);
    state->step_index = event->step_index;
    state->step_phase = event->phase;
    state->step_attempts = event->attempt;
    state->step_wait_ticks = 0;
    state->step_wait_fresh = 1u;
    if (event->phase == WORK_PHASE_ACT) state->input_done = 0u;
    if (event->phase != WORK_PHASE_CHECK) {
        state->verify_asked_pending = 0u;
        state->verify_wait_ticks = 0u;
        state->verify_wait_fresh = 0u;
    }
    state->waiting_verify = event->phase == WORK_PHASE_CHECK ? 1u : 0u;
    state->run_phase = run_step_is_gate(state, event->step_index) ? RUN_STATE_AT_GATE : RUN_STATE_RUNNING;
}

void run_state_on_step_ended(run_state *state, const ev_head *head, const work_step_ended *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) return;
    state->last_step_index = event->step_index;
    state->waiting_verify = 0;
    state->verify_asked_pending = 0u;
    state->verify_wait_ticks = 0u;
    state->verify_wait_fresh = 0u;
    if (event->result == WORK_STEP_RES_OK || event->result == WORK_STEP_RES_SKIPPED) {
        state->step_phase = WORK_PHASE_NONE;
    }
    if (event->result == WORK_STEP_RES_OK && event->step_index < RUN_MAX_STEPS &&
        (uint32_t)event->step_index + 1u >= state->step_count &&
        (state->steps[event->step_index].flags & WORK_STEP_FLAG_SUBMIT) != 0u) {
        state->waiting_readback = 1u;
        state->step_wait_ticks = 0u;
        state->step_wait_fresh = 1u;
        state->run_phase = RUN_STATE_WAIT_READBACK;
    }
}

void run_state_on_verify_asked(run_state *state, const ev_head *head, const work_verify_asked *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) return;
    state->waiting_verify = 1;
    state->verify_asked_pending = 1u;
    state->verify_wait_ticks = 0u;
    state->verify_wait_fresh = 1u;
    state->verify_question = event->question_code;
}

void run_state_on_verify_answered(run_state *state, const ev_head *head, const work_verify_answered *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) return;
    if (event->step_index != state->step_index) return;
    state->waiting_verify = 0;
    state->verify_asked_pending = 0u;
}

void run_state_on_verify_replied(run_state *state, const ev_head *head, const work_verify_replied *event) {
    (void)head;
    if (event->question_kind != WORK_QKIND_STEP) return;
    if (state->active == 0u || event->run_id != state->run_id) return;
    if (event->step_index != state->step_index) return;
    state->waiting_verify = 0;
    state->verify_asked_pending = 0u;
}

void run_state_on_run_stop_detail(run_state *state, const ev_head *head, const work_run_stop_detail *event) {
    (void)head;
    if (event->run_id != state->run_id && event->run_id != state->last_run_id) return;
    state->last_stop_detail = event->detail;
}

void run_state_on_gate_opened(run_state *state, const ev_head *head, const work_gate_opened *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) return;
    if (memcmp(event->job_id, state->active_job_id, WORK_JOB_ID_BYTES) != 0) return;
    if (memcmp(event->pub_id, state->active_pub_id, WORK_PUB_ID_BYTES) != 0) return;
    state->gate_open = 1;
    state->gate_refused_flag = 0;
}

void run_state_on_gate_refused(run_state *state, const ev_head *head, const work_gate_refused *event) {
    (void)head;
    if (state->active == 0u || event->run_id != state->run_id) return;
    state->gate_open = 0;
    state->gate_refused_flag = 1;
}

static uint8_t run_end_phase(uint8_t result) {
    if (result == WORK_RESULT_DONE) return RUN_STATE_DONE;
    if (result == WORK_RESULT_WAITS_PERSON) return RUN_STATE_WAITING_PERSON;
    if (result == WORK_RESULT_UNKNOWN) return RUN_STATE_UNKNOWN;
    return RUN_STATE_STOPPED;
}

void run_state_on_run_ended(run_state *state, const ev_head *head, const work_run_ended *event) {
    (void)head;
    if (event->result < WORK_RESULT_DONE || event->result > WORK_RESULT_MAX) return;
    state->active = 0;
    state->step_phase = WORK_PHASE_NONE;
    state->waiting_verify = 0;
    state->verify_asked_pending = 0u;
    state->verify_wait_ticks = 0u;
    state->verify_wait_fresh = 0u;
    state->step_wait_fresh = 0u;
    state->input_done = 0u;
    state->waiting_readback = 0;
    state->bound_valid = 0u;
    state->last_run_id = event->run_id;
    state->last_step_index = event->last_step;
    state->last_result = event->result;
    state->last_stop_reason = event->stop_reason;
    state->last_next_action = event->next_action;
    state->run_phase = run_end_phase(event->result);
}

void run_state_on_tick(run_state *state, const ev_head *head, const work_tick *event) {
    (void)head;
    if (state->active == 0u) return;
    state->step_wait_ticks = run_add_ticks_sat(state->step_wait_ticks, event->count);
    state->total_wait_ticks = run_add_ticks_sat(state->total_wait_ticks, event->count);
    if (state->verify_asked_pending != 0u) {
        state->verify_wait_ticks = run_add_ticks_sat(state->verify_wait_ticks, event->count);
    }
}

void run_state_on_screen_frame(run_state *state, const ev_head *head, const work_guest_screen_frame *event) {
    (void)head;
    memcpy(state->last_frame_hash, event->hash, sizeof state->last_frame_hash);
    state->has_frame = 1;
}

void run_state_on_console_locked(run_state *state, const ev_head *head, const work_guest_console_locked *event) {
    (void)head;
    (void)event;
    state->console_locked = 1;
}

void run_state_on_console_unlocked(run_state *state, const ev_head *head, const guest_console_unlocked *event) {
    (void)head;
    (void)event;
    state->console_locked = 0;
}

void run_state_on_rb_wait_set(run_state *state, const ev_head *head, const work_readback_wait_set *event) {
    (void)head;
    if (event->wait_ticks < WORK_READBACK_WAIT_MIN_TICKS || event->wait_ticks > WORK_READBACK_WAIT_MAX_TICKS) return;
    state->readback_wait_ticks = event->wait_ticks;
    state->readback_wait_set = 1u;
}

static bool run_media_byte_ok(const unsigned char *bytes, uint16_t idx, uint16_t len) {
    if (bytes[idx] < 0x20u || bytes[idx] == 0x7fu) return false;
    return !(idx + 1u < len && bytes[idx] == '.' && bytes[idx + 1u] == '.');
}

static bool run_media_dir_valid(const unsigned char *bytes, uint16_t len) {
    if (bytes == NULL || len == 0u || len > WORK_MEDIA_DIR_MAX || bytes[0] != '/') return false;
    if (len > 1u && bytes[len - 1u] == '/') return false;
    for (uint16_t idx = 0u; idx < len; idx++) {
        if (!run_media_byte_ok(bytes, idx, len)) return false;
    }
    return true;
}

void run_state_on_content_bound(run_state *state, const ev_head *head, const work_content_bound *event, ev_bytes tail) {
    (void)head;
    if (event->field_count > WORK_CONTENT_TEXT_FIELDS_MAX || event->has_text_blob > 1u) return;
    if (event->image_count > WORK_CONTENT_IMAGES_MAX) return;
    if (tail.len != (uint32_t)event->field_count * WORK_CONTENT_FIELD_BYTES) return;
    if (event->field_count > 0u && tail.bytes == NULL) return;
    memcpy(state->bound_job_id, event->job_id, WORK_JOB_ID_BYTES);
    memcpy(state->bound_text_blob_hash, event->text_blob_hash, WORK_HASH_BYTES);
    memcpy(state->bound_image_hashes, event->image_hashes, WORK_CONTENT_IMAGE_HASHES_BYTES);
    memset(state->bound_fields, 0, sizeof state->bound_fields);
    for (uint16_t idx = 0u; idx < event->field_count; idx++) {
        memcpy(&state->bound_fields[idx], tail.bytes + (uint32_t)idx * WORK_CONTENT_FIELD_BYTES,
               WORK_CONTENT_FIELD_BYTES);
    }
    state->bound_field_count = event->field_count;
    state->bound_has_text_blob = event->has_text_blob;
    state->bound_image_count = event->image_count;
    state->bound_valid = 1u;
}

void run_state_on_content_failed(run_state *state, const ev_head *head, const work_content_failed *event) {
    (void)head;
    if (state->bound_valid != 0u && memcmp(state->bound_job_id, event->job_id, WORK_JOB_ID_BYTES) == 0) {
        state->bound_valid = 0u;
    }
}

void run_state_on_media_dir_set(run_state *state, const ev_head *head, const work_media_dir_set *event, ev_bytes tail) {
    uint8_t byte_len = 0u;
    (void)head;
    if (event->path_bytes != tail.len || !run_media_dir_valid(tail.bytes, event->path_bytes)) return;
    memcpy(state->media_dir, tail.bytes, event->path_bytes);
    memcpy(&byte_len, &event->path_bytes, 1u);
    state->media_dir_len = byte_len;
}

static bool run_mods_entries_ok(const run_state *state, ev_bytes tail, uint16_t count) {
    for (uint16_t idx = 0u; idx < count; idx++) {
        uint8_t mod = tail.bytes[idx];
        bool bad = state->steps[idx].kind == WORK_STEP_KEY ? !run_key_chord_allowed(state->steps[idx].key_code, mod) : mod != 0u;
        if (bad) return false;
    }
    return true;
}

static bool run_mods_tail_ok(const run_state *state, const work_playbook_mods_set *hdr, ev_bytes tail) {
    if (state->has_playbook == 0u || hdr->step_count == 0u || hdr->step_count != state->step_count) return false;
    if (hdr->step_count > RUN_MAX_STEPS || tail.len != hdr->step_count || tail.bytes == NULL) return false;
    if (memcmp(hdr->playbook_hash, state->playbook_hash, WORK_HASH_BYTES) != 0) return false;
    return run_mods_entries_ok(state, tail, hdr->step_count);
}

void run_on_playbook_mods(const ev_view *view, const ev_head *head, const work_playbook_mods_set *event, ev_out *out) {
    const run_state *state = run_read_state(view);
    uint32_t tail_bytes = 0u;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (state == NULL) return;
    if (state->active != 0u) { run_emit_reject(out, state->run_id, WORK_REJECT_BUSY, 0u); return; }
    if (head->len < sizeof *event || !run_mods_tail_ok(state, event, (ev_bytes){.bytes = tail, .len = tail_bytes})) {
        run_emit_reject(out, state->run_id, WORK_REJECT_BAD_PLAYBOOK, event->step_count);
    }
}

void run_state_on_playbook_mods(run_state *state, const ev_head *head, const work_playbook_mods_set *event, ev_bytes tail) {
    (void)head;
    if (state->active != 0u || !run_mods_tail_ok(state, event, tail)) return;
    memcpy(state->step_mods, tail.bytes, event->step_count);
}

uint32_t run_pack_playbook_mods(const work_playbook_mods_set *header, const uint8_t *mods,
                                unsigned char *buffer, uint32_t buffer_bytes) {
    uint32_t total;
    if (header == NULL || mods == NULL || buffer == NULL || header->step_count == 0u || header->step_count > RUN_MAX_STEPS) return 0u;
    total = WORK_PLAYBOOK_MODS_SET_BYTES + header->step_count;
    if (total > buffer_bytes) return 0u;
    memcpy(buffer, header, WORK_PLAYBOOK_MODS_SET_BYTES);
    memcpy(buffer + WORK_PLAYBOOK_MODS_SET_BYTES, mods, header->step_count);
    return total;
}

uint8_t run_step_modifiers(const run_state *state, uint16_t step_index) {
    if (state == NULL || step_index >= RUN_MAX_STEPS) return 0u;
    return state->step_mods[step_index];
}
