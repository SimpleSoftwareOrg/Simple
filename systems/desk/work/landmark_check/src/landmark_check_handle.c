#include <string.h>

#include "systems/desk/work/landmark_check/src/landmark_check_internal.h"

static void landmark_check_emit_failed(ev_out *out, const landmark_check_state *state) {
    work_guest_landmark_checked checked = {0};
    checked.check_id = state->check_id;
    checked.site_id = state->site_id;
    checked.passed = 0u;
    (void)landmark_check_emit_checked(out, &checked);
}

void landmark_check_on_request(const ev_view *view, const ev_head *head,
                               const work_guest_landmark_wanted *event, ev_out *out) {
    const landmark_check_state *state = landmark_check_read_state(view);
    uint8_t action;
    (void)head;
    if (state == NULL) return;
    action = landmark_check_request_action(state, event);
    if (action == LANDMARK_CHECK_REQUEST_FRAME) {
        (void)landmark_check_request_frame(out);
        return;
    }
    if (action == LANDMARK_CHECK_REQUEST_FAIL) {
        work_guest_landmark_checked checked = {0};
        checked.check_id = event->check_id;
        checked.site_id = event->site_id;
        checked.passed = 0u;
        (void)landmark_check_emit_checked(out, &checked);
    }
}

void landmark_check_on_playbook(const ev_view *view, const ev_head *head,
                                const work_playbook_loaded *event, ev_out *out) {
    const landmark_check_state *state = landmark_check_read_state(view);
    landmark_check_scan scan;
    uint8_t action;
    uint32_t tail_bytes = 0u;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    (void)head;
    if (state == NULL) return;
    scan = landmark_check_scan_playbook(event, (ev_bytes){.bytes = tail, .len = tail_bytes});
    action = landmark_check_playbook_action(state, event, &scan);
    if (action == LANDMARK_CHECK_PLAYBOOK_FRAME) {
        (void)landmark_check_request_frame(out);
        return;
    }
}

void landmark_check_on_screen_frame(const ev_view *view, const ev_head *head,
                                    const work_guest_screen_frame *event, ev_out *out) {
    const landmark_check_state *state = landmark_check_read_state(view);
    (void)head;
    if (state == NULL || state->phase != LANDMARK_CHECK_PHASE_FRAME) return;
    if (event->step_num != (uint32_t)GUEST_SCREEN_LANDMARK_STEP) return;
    (void)landmark_check_request_verify(out, event->hash);
    landmark_check_wake_after_step(state, out);
}

void landmark_check_on_screen_refused(const ev_view *view, const ev_head *head,
                                      const work_guest_screen_refused *event, ev_out *out) {
    const landmark_check_state *state = landmark_check_read_state(view);
    (void)head;
    (void)event;
    if (state == NULL || state->phase != LANDMARK_CHECK_PHASE_FRAME) return;
    landmark_check_emit_failed(out, state);
}

void landmark_check_on_verify_replied(const ev_view *view, const ev_head *head,
                                      const work_verify_replied *event, ev_out *out) {
    const landmark_check_state *state = landmark_check_read_state(view);
    work_guest_landmark_checked checked = {0};
    (void)head;
    if (state == NULL || !landmark_check_reply_matches(state, event)) return;
    checked.check_id = state->check_id;
    checked.site_id = state->site_id;
    checked.passed = event->answer_code == WORK_VERIFY_YES ? 1u : 0u;
    (void)landmark_check_emit_checked(out, &checked);
}

void landmark_check_on_clock_tick(const ev_view *view, const ev_head *head,
                                  const clock_tick *event, ev_out *out) {
    const landmark_check_state *state = landmark_check_read_state(view);
    uint32_t delta;
    uint32_t next;
    if (state == NULL || state->phase != LANDMARK_CHECK_PHASE_VERIFY) return;
    delta = landmark_check_clock_delta(state->verify_wait_fresh, event->missed);
    next = landmark_check_add_ticks_sat(state->verify_wait_ticks, delta);
    if (next >= landmark_check_timeout_limit(state)) {
        landmark_check_emit_failed(out, state);
        return;
    }
    landmark_check_wake_after_tick(head, event, out);
}

void landmark_check_on_tick(const ev_view *view, const ev_head *head,
                            const work_tick *event, ev_out *out) {
    const landmark_check_state *state = landmark_check_read_state(view);
    uint32_t next;
    (void)head;
    if (state == NULL || state->phase != LANDMARK_CHECK_PHASE_VERIFY) return;
    next = landmark_check_add_ticks_sat(state->verify_wait_ticks, event->count);
    if (next >= landmark_check_timeout_limit(state)) landmark_check_emit_failed(out, state);
}
