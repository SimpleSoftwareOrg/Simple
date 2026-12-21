#include <string.h>

#include "systems/desk/work/verify/src/verify_glue.h"

uint16_t verify_effective_max_tries(uint16_t value) {
    if (value == 0u) return WORK_READBACK_TRIES_DEFAULT;
    if (value > WORK_READBACK_TRIES_MAX) return WORK_READBACK_TRIES_MAX;
    return value;
}

uint16_t verify_effective_spacing(uint16_t value) {
    if (value == 0u) return WORK_READBACK_SPACING_DEFAULT;
    if (value > WORK_READBACK_SPACING_MAX) return WORK_READBACK_SPACING_MAX;
    return value;
}

static bool verify_rb_step_valid(const work_step *step) {
    if (step->kind < WORK_STEP_MOVE || step->kind > WORK_STEP_MAX) return false;
    if ((step->flags & WORK_STEP_FLAG_SUBMIT) != 0u) return false;
    if (step->question_code > WORK_QID_MAX) return false;
    return step->reserved[0] == 0u && step->reserved[1] == 0u && step->reserved[2] == 0u;
}

bool verify_readback_header_ok(const work_readback_loaded *header, uint32_t tail_bytes) {
    uint32_t expected;
    if (header == NULL || header->step_count == 0u || header->step_count > WORK_READBACK_STEPS_MAX) return false;
    if (header->address_step >= header->step_count) return false;
    if (header->max_tries > WORK_READBACK_TRIES_MAX || header->spacing_ticks > WORK_READBACK_SPACING_MAX) {
        return false;
    }
    expected = (uint32_t)header->step_count * WORK_STEP_BYTES;
    return tail_bytes == expected;
}

bool verify_readback_steps_ok(const work_step *steps, uint16_t count) {
    uint16_t index;
    if (steps == NULL || count == 0u || count > WORK_READBACK_STEPS_MAX) return false;
    for (index = 0; index < count; index++) {
        if (!verify_rb_step_valid(&steps[index])) return false;
    }
    return true;
}

bool verify_readback_tail_ok(const unsigned char *tail, uint32_t tail_bytes, uint16_t count) {
    uint16_t index;
    work_step step;
    if (tail == NULL || count == 0u || count > WORK_READBACK_STEPS_MAX) return false;
    if (tail_bytes != (uint32_t)count * WORK_STEP_BYTES) return false;
    for (index = 0; index < count; index++) {
        memcpy(&step, tail + (uint32_t)index * WORK_STEP_BYTES, sizeof step);
        if (!verify_rb_step_valid(&step)) return false;
    }
    return true;
}

uint32_t verify_pack_readback(const work_readback_loaded *header, const work_step *steps,
                              unsigned char *buffer, uint32_t buffer_bytes) {
    uint32_t tail_bytes;
    uint32_t total;
    if (header == NULL || buffer == NULL || !verify_readback_steps_ok(steps, header->step_count)) return 0u;
    if (header->address_step >= header->step_count) return 0u;
    if (header->max_tries > WORK_READBACK_TRIES_MAX || header->spacing_ticks > WORK_READBACK_SPACING_MAX) return 0u;
    tail_bytes = (uint32_t)header->step_count * WORK_STEP_BYTES;
    total = WORK_READBACK_LOADED_BYTES + tail_bytes;
    if (total > buffer_bytes) return 0u;
    memcpy(buffer, header, WORK_READBACK_LOADED_BYTES);
    memcpy(buffer + WORK_READBACK_LOADED_BYTES, steps, tail_bytes);
    return total;
}

static uint16_t verify_cstr_len(const char *text, uint16_t limit) {
    uint16_t length = 0;
    while (length < limit && text[length] != '\0') {
        length += 1u;
    }
    return length;
}

static bool verify_rb_ref_in(const char *text_ref, uint16_t len, const char *const *names, uint32_t count) {
    for (uint32_t index = 0u; index < count; index++) {
        size_t name_len = strlen(names[index]);
        if (name_len == len && memcmp(text_ref, names[index], name_len) == 0) return true;
    }
    return false;
}

static bool verify_rb_ref_allowed(uint8_t step_kind, const char *text_ref, uint16_t len) {
    static const char *const fields[9] = {"title", "short_text", "body_text", "event_date", "event_time",
                                          "lineup", "dress_code", "ticket_note", "event_url"};
    static const char *const slots[4] = {"image_1", "image_2", "image_3", "image_4"};
    if (step_kind == WORK_STEP_TYPE) return verify_rb_ref_in(text_ref, len, fields, 9u);
    if (step_kind == WORK_STEP_UPLOAD) return verify_rb_ref_in(text_ref, len, slots, 4u);
    return false;
}

static bool verify_rb_key_allowed(uint16_t key_code) {
    return key_code == GUEST_KEY_ENTER || key_code == GUEST_KEY_TAB || key_code == GUEST_KEY_ESCAPE ||
           key_code == GUEST_KEY_BACKSPACE || key_code == GUEST_KEY_ARROW_DOWN ||
           key_code == GUEST_KEY_ARROW_UP || key_code == GUEST_KEY_SPACE;
}

static bool verify_rb_emit_type(const work_step *step, ev_out *out) {
    uint16_t raw_len = verify_cstr_len(step->text_ref, WORK_NAME_BYTES);
    uint16_t text_len = verify_rb_ref_allowed(step->kind, step->text_ref, raw_len) ? raw_len : 0u;
    guest_input_type_wanted typed = {text_len, {0}};
    unsigned char *tail = verify_emit_type(out, &typed, text_len);
    if (tail == NULL) return false;
    if (text_len > 0u) memcpy(tail, step->text_ref, text_len);
    ev_commit(out);
    return true;
}

static bool verify_rb_emit_key(const work_step *step, uint16_t site_id, ev_out *out) {
    uint16_t key_code = verify_rb_key_allowed(step->key_code) ? step->key_code : 0u;
    guest_input_key_wanted key = {key_code, site_id, 0u, 0u, {0}};
    return verify_emit_key(out, &key);
}

bool verify_readback_emit_step(const verify_state *state, uint16_t step_index, ev_out *out) {
    const work_step *step;
    if (step_index >= state->readback_step_count || step_index >= WORK_READBACK_STEPS_MAX) return false;
    step = &state->readback_steps[step_index];
    if (step->kind == WORK_STEP_MOVE) {
        guest_input_move_wanted move = {step->pos_x, step->pos_y, state->site_id, {0}};
        return verify_emit_move(out, &move);
    }
    if (step->kind == WORK_STEP_CLICK) {
        guest_input_click_wanted click = {step->pos_x, step->pos_y, state->site_id, GUEST_BTN_LEFT, 0u, {0}};
        return verify_emit_click(out, &click);
    }
    if (step->kind == WORK_STEP_TYPE || step->kind == WORK_STEP_UPLOAD) return verify_rb_emit_type(step, out);
    if (step->kind == WORK_STEP_KEY) return verify_rb_emit_key(step, state->site_id, out);
    guest_screen_wanted screen = {step_index, 0u, {0}};
    return verify_emit_screen_wanted(out, &screen);
}

void verify_readback_emit_end(const verify_state *state, ev_out *out, verify_rb_end_spec spec,
                              const uint8_t frame_hash[WORK_HASH_BYTES]) {
    work_readback_ended ended = {0};
    uint16_t url_len = (spec.result == WORK_RB_RES_LIVE && state->readback_url_len <= WORK_READBACK_URL_MAX)
                           ? state->readback_url_len
                           : 0u;
    unsigned char *tail;
    memcpy(ended.job_id, state->readback_job_id, sizeof ended.job_id);
    memcpy(ended.pub_id, state->readback_pub_id, sizeof ended.pub_id);
    memcpy(ended.frame_hash, frame_hash, sizeof ended.frame_hash);
    ended.run_id = state->readback_run_id;
    ended.tries_done = spec.tries_done <= WORK_READBACK_TRIES_MAX ? spec.tries_done : WORK_READBACK_TRIES_MAX;
    ended.url_bytes = url_len;
    ended.result = spec.result;
    ended.next_action = spec.next_action;
    ended.stop_reason = spec.stop_reason;
    tail = verify_emit_readback_ended(out, &ended, url_len);
    if (tail == NULL) return;
    if (url_len > 0u) memcpy(tail, state->readback_url, url_len);
    ev_commit(out);
}

static void verify_readback_emit_missing(const verify_state *state, ev_out *out) {
    work_readback_ended ended = {0};
    unsigned char *tail;
    memcpy(ended.job_id, state->active_job_id, sizeof ended.job_id);
    memcpy(ended.pub_id, state->active_pub_id, sizeof ended.pub_id);
    memcpy(ended.frame_hash, state->last_frame_hash, sizeof ended.frame_hash);
    ended.run_id = state->run_id;
    ended.result = WORK_RB_RES_UNKNOWN;
    ended.next_action = WORK_NEXT_PERSON;
    ended.stop_reason = WORK_STOP_NONE;
    tail = verify_emit_readback_ended(out, &ended, 0u);
    if (tail != NULL) ev_commit(out);
}

void verify_readback_begin_ex(const verify_state *state, ev_out *out, uint8_t trigger, bool emit_missing) {
    work_readback_started started = {.run_id = state->run_id, .try_index = 1u, .trigger = trigger,
                                     .max_tries = verify_effective_max_tries(state->readback_max_tries)};
    if (state->readback_started_for_run != 0u) return;
    if (state->has_readback == 0u || state->readback_step_count == 0u) {
        if (emit_missing) verify_readback_emit_missing(state, out);
        return;
    }
    if (state->console_locked != 0u) { verify_wake_after_step(state, out); return; }
    memcpy(started.job_id, state->active_job_id, sizeof started.job_id);
    memcpy(started.pub_id, state->active_pub_id, sizeof started.pub_id);
    (void)verify_emit_readback_started(out, &started);
    (void)verify_readback_emit_step(state, 0u, out);
    verify_wake_after_step(state, out);
}

void verify_readback_begin(const verify_state *state, ev_out *out, uint8_t trigger) {
    verify_readback_begin_ex(state, out, trigger, true);
}

static void verify_rb_retry_tick(const verify_state *state, uint32_t delta, ev_out *out) {
    uint16_t spacing = verify_effective_spacing(state->readback_spacing_ticks);
    uint16_t max_tries = verify_effective_max_tries(state->readback_max_tries);
    uint32_t total = verify_add_ticks_sat(state->readback_wait_ticks, delta);
    work_readback_started started = {0};
    if (total < spacing || state->readback_tries >= max_tries) return;
    memcpy(started.job_id, state->readback_job_id, sizeof started.job_id);
    memcpy(started.pub_id, state->readback_pub_id, sizeof started.pub_id);
    started.run_id = state->readback_run_id;
    started.try_index = state->readback_tries;
    started.try_index += 1u;
    started.max_tries = max_tries;
    started.trigger = state->readback_trigger == 0u ? WORK_RB_TRIGGER_UNKNOWN : state->readback_trigger;
    (void)verify_emit_readback_started(out, &started);
    (void)verify_readback_emit_step(state, 0u, out);
}

void verify_readback_on_tick(const verify_state *state, uint32_t delta, ev_out *out) {
    if (state->readback_phase == VERIFY_RB_WALKING) {
        guest_screen_wanted screen = {state->readback_step_index, 0u, {0}};
        (void)verify_emit_screen_wanted(out, &screen);
        return;
    }
    if (state->readback_phase == VERIFY_RB_WAIT_RETRY) verify_rb_retry_tick(state, delta, out);
}

void verify_readback_on_frame(const verify_state *state, const work_guest_screen_frame *event, ev_out *out) {
    if (state->readback_phase != VERIFY_RB_WAIT_FRAME) return;
    if (state->readback_step_count == 0u || state->readback_step_count > WORK_READBACK_STEPS_MAX) return;
    if (state->readback_step_index >= state->readback_step_count) return;
    if ((uint32_t)state->readback_step_index + 1u < state->readback_step_count) {
        uint16_t next_index = state->readback_step_index;
        next_index += 1u;
        (void)verify_readback_emit_step(state, next_index, out);
        return;
    }
    work_verify_asked asked = {0};
    memcpy(asked.frame_hash, event->hash, sizeof asked.frame_hash);
    asked.run_id = state->readback_run_id;
    asked.step_index = state->readback_step_index <= WORK_STEP_INDEX_MAX ? state->readback_step_index : 0u;
    asked.question_code = WORK_QID_READBACK_OUTCOME;
    (void)verify_emit_verify_asked(out, &asked);
    verify_wake_after_step(state, out);
}

static bool verify_rb_reply_valid(const verify_state *state, const work_verify_answered *event) {
    if (event->question_code != WORK_QID_READBACK_OUTCOME) return false;
    return verify_hash_equal(event->frame_hash, state->pending_frame_hash);
}

void verify_readback_answer(const verify_state *state, const work_verify_answered *event, ev_out *out) {
    verify_rb_end_spec spec = {WORK_RB_RES_UNKNOWN, WORK_NEXT_PERSON, WORK_STOP_VERIFIER_UNAVAILABLE,
                               state->readback_tries};
    uint16_t max_tries = verify_effective_max_tries(state->readback_max_tries);
    if (!verify_rb_reply_valid(state, event)) {
        verify_readback_emit_end(state, out, spec, state->readback_frame_hash);
        return;
    }
    if (event->answer_code == WORK_VERIFY_REFUSED) spec.stop_reason = WORK_STOP_VERIFIER_REFUSED;
    if (event->answer_code == WORK_VERIFY_PRESENT) {
        spec.result = WORK_RB_RES_LIVE;
        spec.next_action = WORK_NEXT_NONE;
        spec.stop_reason = WORK_STOP_NONE;
    } else if (event->answer_code == WORK_VERIFY_ABSENT && state->readback_tries < max_tries) {
        return;
    } else if (event->answer_code == WORK_VERIFY_ABSENT || event->answer_code == WORK_VERIFY_AMBIGUOUS) {
        spec.stop_reason = WORK_STOP_NONE;
    }
    verify_readback_emit_end(state, out, spec, event->frame_hash);
}
