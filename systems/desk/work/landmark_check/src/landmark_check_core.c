#include <string.h>

#include "systems/desk/work/landmark_check/src/landmark_check_internal.h"

bool landmark_check_request_frame(ev_out *out) {
    work_guest_screen_wanted wanted = {0};
    wanted.step_num = (uint32_t)GUEST_SCREEN_LANDMARK_STEP;
    wanted.short_lived = LANDMARK_CHECK_FRAME_SHORT;
    return landmark_check_emit_screen_wanted(out, &wanted);
}

bool landmark_check_request_verify(ev_out *out, const uint8_t frame_hash[WORK_HASH_BYTES]) {
    work_verify_asked asked = {0};
    memcpy(asked.frame_hash, frame_hash, WORK_HASH_BYTES);
    asked.run_id = WORK_LANDMARK_RUN_ID;
    asked.step_index = WORK_LANDMARK_STEP_INDEX;
    asked.question_code = WORK_QID_SESSION_ALIVE;
    return landmark_check_emit_verify_asked(out, &asked);
}

void landmark_check_wake_after_step(const landmark_check_state *state, ev_out *out) {
    clockwake_need need = {.seconds = 1u, .data_time = false};
    (void)clockwake_after_step(out, LANDMARK_CHECK_SLOT_CLOCK_WAKE, need, state->wake_s);
}

void landmark_check_wake_after_tick(const ev_head *head, const clock_tick *event, ev_out *out) {
    clockwake_need need = {.seconds = 1u, .data_time = false};
    (void)head;
    (void)clockwake_after_tick(out, LANDMARK_CHECK_SLOT_CLOCK_WAKE, need, event);
}

uint32_t landmark_check_add_ticks_sat(uint32_t base, uint32_t delta) {
    if (UINT32_MAX - base < delta) return UINT32_MAX;
    return base + delta;
}

uint32_t landmark_check_clock_delta(uint8_t fresh, uint32_t missed) {
    if (fresh != 0u) return 1u;
    return missed == UINT32_MAX ? UINT32_MAX : missed + 1u;
}

uint32_t landmark_check_timeout_limit(const landmark_check_state *state) {
    if (state == NULL || state->verify_timeout_set == 0u) {
        return LANDMARK_CHECK_TIMEOUT_DEFAULT_TICKS;
    }
    if (state->verify_timeout_ticks < LANDMARK_CHECK_TIMEOUT_MIN_TICKS ||
        state->verify_timeout_ticks > LANDMARK_CHECK_TIMEOUT_MAX_TICKS) {
        return LANDMARK_CHECK_TIMEOUT_DEFAULT_TICKS;
    }
    return state->verify_timeout_ticks;
}

landmark_check_scan landmark_check_scan_playbook(const work_playbook_loaded *header, ev_bytes tail) {
    landmark_check_scan scan = {0};
    uint32_t expected;
    if (header == NULL || header->step_count == 0u || header->step_count > WORK_STEPS_MAX) return scan;
    if (header->gate_step >= header->step_count) return scan;
    expected = (uint32_t)header->step_count * WORK_STEP_BYTES;
    if (tail.len != expected || tail.bytes == NULL) return scan;
    scan.valid = 1u;
    for (uint16_t index = 0u; index < header->step_count; index++) {
        work_step step;
        memcpy(&step, tail.bytes + (uint32_t)index * WORK_STEP_BYTES, sizeof step);
        if ((step.flags & WORK_STEP_FLAG_LANDMARK) != 0u ||
            step.question_code == WORK_QID_SESSION_ALIVE) {
            scan.has_landmark = 1u;
            return scan;
        }
    }
    return scan;
}

const landmark_check_playbook *landmark_check_find_playbook(const landmark_check_state *state,
                                                           const uint8_t playbook_hash[WORK_HASH_BYTES]) {
    for (uint32_t index = 0u; index < LANDMARK_CHECK_PLAYBOOKS_MAX; index++) {
        const landmark_check_playbook *book = &state->playbooks[index];
        if (book->used != 0u && memcmp(book->playbook_hash, playbook_hash, WORK_HASH_BYTES) == 0) {
            return book;
        }
    }
    return NULL;
}

bool landmark_check_playbook_insert(landmark_check_state *state, const work_playbook_loaded *event,
                                    const landmark_check_scan *scan) {
    uint32_t index = state->playbook_cursor % LANDMARK_CHECK_PLAYBOOKS_MAX;
    landmark_check_playbook *book = &state->playbooks[index];
    for (uint32_t slot = 0u; slot < LANDMARK_CHECK_PLAYBOOKS_MAX; slot++) {
        if (state->playbooks[slot].used != 0u &&
            memcmp(state->playbooks[slot].playbook_hash, event->playbook_hash, WORK_HASH_BYTES) == 0) {
            book = &state->playbooks[slot];
            break;
        }
    }
    if (book->used == 0u || memcmp(book->playbook_hash, event->playbook_hash, WORK_HASH_BYTES) != 0) {
        memset(book, 0, sizeof *book);
        book->used = 1u;
        state->playbook_cursor = (index + 1u) % LANDMARK_CHECK_PLAYBOOKS_MAX;
    }
    memcpy(book->playbook_hash, event->playbook_hash, WORK_HASH_BYTES);
    book->has_landmark = scan->has_landmark;
    return true;
}

bool landmark_check_reply_matches(const landmark_check_state *state, const work_verify_replied *event) {
    if (state->phase != LANDMARK_CHECK_PHASE_VERIFY) return false;
    if (event->question_kind != WORK_QKIND_LANDMARK) return false;
    if (event->question_code != WORK_QID_SESSION_ALIVE) return false;
    return memcmp(event->frame_hash, state->frame_hash, WORK_HASH_BYTES) == 0;
}

void landmark_check_clear_active(landmark_check_state *state) {
    state->phase = LANDMARK_CHECK_PHASE_IDLE;
    state->check_id = 0u;
    state->landmark_code = 0u;
    state->site_id = 0u;
    state->verify_wait_ticks = 0u;
    state->verify_wait_fresh = 0u;
    memset(state->playbook_hash, 0, sizeof state->playbook_hash);
    memset(state->frame_hash, 0, sizeof state->frame_hash);
}

uint8_t landmark_check_phase(const landmark_check_state *state) {
    return state == NULL ? LANDMARK_CHECK_PHASE_IDLE : state->phase;
}

uint64_t landmark_check_check_id(const landmark_check_state *state) {
    return state == NULL ? 0u : state->check_id;
}

uint16_t landmark_check_site_id(const landmark_check_state *state) {
    return state == NULL ? 0u : state->site_id;
}

bool landmark_check_run_active(const landmark_check_state *state) {
    return state != NULL && state->run_active != 0u;
}

bool landmark_check_console_unlocked(const landmark_check_state *state) {
    return state != NULL && state->console_unlocked != 0u;
}

uint32_t landmark_check_timeout_ticks(const landmark_check_state *state) {
    return landmark_check_timeout_limit(state);
}

uint32_t landmark_check_wait_ticks(const landmark_check_state *state) {
    return state == NULL ? 0u : state->verify_wait_ticks;
}

bool landmark_check_playbook_known(const landmark_check_state *state,
                                   const uint8_t playbook_hash[WORK_HASH_BYTES]) {
    if (state == NULL || playbook_hash == NULL) return false;
    return landmark_check_find_playbook(state, playbook_hash) != NULL;
}

void landmark_check_set_request(landmark_check_state *state, uint8_t phase,
                                const work_guest_landmark_wanted *event) {
    state->check_id = event->check_id;
    state->site_id = event->site_id;
    state->landmark_code = event->landmark_code;
    state->phase = phase;
    state->verify_wait_ticks = 0u;
    state->verify_wait_fresh = 0u;
    memcpy(state->playbook_hash, event->playbook_hash, WORK_HASH_BYTES);
    memset(state->frame_hash, 0, sizeof state->frame_hash);
}

uint8_t landmark_check_request_action(const landmark_check_state *state,
                                      const work_guest_landmark_wanted *event) {
    const landmark_check_playbook *book;
    if (state == NULL) return LANDMARK_CHECK_REQUEST_IGNORE;
    if (state->phase != LANDMARK_CHECK_PHASE_IDLE || state->run_active != 0u) {
        return LANDMARK_CHECK_REQUEST_IGNORE;
    }
    if (state->console_unlocked != 0u || state->locked_blocked != 0u) {
        return LANDMARK_CHECK_REQUEST_IGNORE;
    }
    if (event->check_id == 0u || event->site_id == 0u) return LANDMARK_CHECK_REQUEST_IGNORE;
    book = landmark_check_find_playbook(state, event->playbook_hash);
    if (book == NULL) return LANDMARK_CHECK_REQUEST_PENDING;
    if (book->has_landmark != 0u) return LANDMARK_CHECK_REQUEST_FRAME;
    return LANDMARK_CHECK_REQUEST_IGNORE;
}

uint8_t landmark_check_playbook_action(const landmark_check_state *state,
                                       const work_playbook_loaded *event, const landmark_check_scan *scan) {
    if (state->phase != LANDMARK_CHECK_PHASE_PENDING) return LANDMARK_CHECK_PLAYBOOK_NONE;
    if (memcmp(state->playbook_hash, event->playbook_hash, WORK_HASH_BYTES) != 0) {
        return LANDMARK_CHECK_PLAYBOOK_NONE;
    }
    if (scan->valid == 0u) return LANDMARK_CHECK_PLAYBOOK_NONE;
    return scan->has_landmark != 0u ? LANDMARK_CHECK_PLAYBOOK_FRAME : LANDMARK_CHECK_PLAYBOOK_DROP;
}
