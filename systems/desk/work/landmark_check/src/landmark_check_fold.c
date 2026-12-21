#include <string.h>

#include "systems/desk/work/landmark_check/src/landmark_check_internal.h"

static bool landmark_check_run_started_ok(const work_run_started *event) {
    if (event->step_count == 0u || event->step_count > WORK_STEPS_MAX) return false;
    return (event->flags & ~WORK_RUN_FLAG_MASK) == 0u;
}

void landmark_check_evt_on_playbook(landmark_check_state *state, const ev_head *head,
                                      const work_playbook_loaded *event, ev_bytes tail) {
    landmark_check_scan scan = landmark_check_scan_playbook(event, tail);
    uint8_t action;
    (void)head;
    if (scan.valid == 0u) return;
    action = landmark_check_playbook_action(state, event, &scan);
    (void)landmark_check_playbook_insert(state, event, &scan);
    if (action == LANDMARK_CHECK_PLAYBOOK_FRAME) {
        state->phase = LANDMARK_CHECK_PHASE_FRAME;
        state->verify_wait_ticks = 0u;
        state->verify_wait_fresh = 0u;
        memset(state->frame_hash, 0, sizeof state->frame_hash);
        return;
    }
    if (action == LANDMARK_CHECK_PLAYBOOK_DROP) landmark_check_clear_active(state);
}

void landmark_check_evt_on_request(landmark_check_state *state, const ev_head *head,
                                     const work_guest_landmark_wanted *event) {
    uint8_t action = landmark_check_request_action(state, event);
    (void)head;
    if (action == LANDMARK_CHECK_REQUEST_PENDING) {
        landmark_check_set_request(state, LANDMARK_CHECK_PHASE_PENDING, event);
    } else if (action == LANDMARK_CHECK_REQUEST_FRAME) {
        landmark_check_set_request(state, LANDMARK_CHECK_PHASE_FRAME, event);
    }
}

void landmark_check_evt_on_screen_frame(landmark_check_state *state, const ev_head *head,
                                          const work_guest_screen_frame *event) {
    (void)head;
    if (state->phase != LANDMARK_CHECK_PHASE_FRAME) return;
    if (event->step_num != (uint32_t)GUEST_SCREEN_LANDMARK_STEP) return;
    memcpy(state->frame_hash, event->hash, WORK_HASH_BYTES);
    state->phase = LANDMARK_CHECK_PHASE_VERIFY;
    state->verify_wait_ticks = 0u;
    state->verify_wait_fresh = 1u;
}

void landmark_check_evt_on_screen_refused(landmark_check_state *state, const ev_head *head,
                                            const work_guest_screen_refused *event) {
    (void)head;
    (void)event;
    if (state->phase == LANDMARK_CHECK_PHASE_FRAME) landmark_check_clear_active(state);
}

void landmark_check_evt_on_verify_replied(landmark_check_state *state, const ev_head *head,
                                            const work_verify_replied *event) {
    (void)head;
    if (!landmark_check_reply_matches(state, event)) return;
    landmark_check_clear_active(state);
}

void landmark_check_evt_on_timeout_set(landmark_check_state *state, const ev_head *head,
                                         const work_verify_timeout_set *event) {
    (void)head;
    if (event->timeout_ticks < LANDMARK_CHECK_TIMEOUT_MIN_TICKS ||
        event->timeout_ticks > LANDMARK_CHECK_TIMEOUT_MAX_TICKS) {
        return;
    }
    state->verify_timeout_ticks = event->timeout_ticks;
    state->verify_timeout_set = 1u;
}

void landmark_check_evt_on_run_started(landmark_check_state *state, const ev_head *head,
                                         const work_run_started *event) {
    (void)head;
    if (!landmark_check_run_started_ok(event)) return;
    state->run_active = 1u;
    if (state->phase != LANDMARK_CHECK_PHASE_IDLE) landmark_check_clear_active(state);
}

void landmark_check_evt_on_run_ended(landmark_check_state *state, const ev_head *head,
                                       const work_run_ended *event) {
    (void)head;
    if (event->result < WORK_RESULT_DONE || event->result > WORK_RESULT_MAX) return;
    state->run_active = 0u;
}

void landmark_check_evt_on_console_locked(landmark_check_state *state, const ev_head *head,
                                            const work_guest_console_locked *event) {
    (void)head;
    (void)event;
    state->console_unlocked = 0u;
    if (state->phase != LANDMARK_CHECK_PHASE_IDLE) {
        landmark_check_clear_active(state);
        state->locked_blocked = 1u;
    }
}

void landmark_check_evt_on_console_unlocked(landmark_check_state *state, const ev_head *head,
                                              const guest_console_unlocked *event) {
    (void)head;
    (void)event;
    state->console_unlocked = 1u;
    state->locked_blocked = 0u;
    if (state->phase != LANDMARK_CHECK_PHASE_IDLE) landmark_check_clear_active(state);
}

static void landmark_check_fold_wait(landmark_check_state *state, uint32_t delta) {
    uint32_t next = landmark_check_add_ticks_sat(state->verify_wait_ticks, delta);
    state->verify_wait_ticks = next;
    state->verify_wait_fresh = 0u;
    if (next >= landmark_check_timeout_limit(state)) landmark_check_clear_active(state);
}

void landmark_check_evt_on_clock_tick(landmark_check_state *state, const ev_head *head,
                                        const clock_tick *event) {
    uint32_t delta;
    (void)head;
    state->wake_s = 0u;
    if (state->phase != LANDMARK_CHECK_PHASE_VERIFY) return;
    delta = landmark_check_clock_delta(state->verify_wait_fresh, event->missed);
    landmark_check_fold_wait(state, delta);
}

void landmark_check_evt_on_clock_wake(landmark_check_state *state, const ev_head *head,
                                        const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}

void landmark_check_evt_on_tick(landmark_check_state *state, const ev_head *head,
                                  const work_tick *event) {
    (void)head;
    if (state->phase != LANDMARK_CHECK_PHASE_VERIFY) return;
    landmark_check_fold_wait(state, event->count);
}

void landmark_check_evt_on_started(landmark_check_state *state, const ev_head *head,
                                     const ev_started *event) {
    (void)head;
    (void)event;
    state->wake_s = 0u;
    if (state->phase != LANDMARK_CHECK_PHASE_IDLE) landmark_check_clear_active(state);
}
