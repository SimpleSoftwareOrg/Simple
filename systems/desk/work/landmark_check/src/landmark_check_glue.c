#include <string.h>

#include "systems/desk/work/landmark_check/src/landmark_check_internal.h"

static void landmark_check_thunk_request(const ev_view *view, const ev_head *head,
                                         const unsigned char *payload, ev_out *out) {
    work_guest_landmark_wanted event;
    memcpy(&event, payload, sizeof event);
    landmark_check_on_request(view, head, &event, out);
}

static void landmark_check_thunk_playbook(const ev_view *view, const ev_head *head,
                                          const unsigned char *payload, ev_out *out) {
    work_playbook_loaded event;
    memcpy(&event, payload, sizeof event);
    landmark_check_on_playbook(view, head, &event, out);
}

static void landmark_check_thunk_screen_frame(const ev_view *view, const ev_head *head,
                                              const unsigned char *payload, ev_out *out) {
    work_guest_screen_frame event;
    memcpy(&event, payload, sizeof event);
    landmark_check_on_screen_frame(view, head, &event, out);
}

static void landmark_check_thunk_screen_refused(const ev_view *view, const ev_head *head,
                                                const unsigned char *payload, ev_out *out) {
    work_guest_screen_refused event;
    memcpy(&event, payload, sizeof event);
    landmark_check_on_screen_refused(view, head, &event, out);
}

static void landmark_check_thunk_verify_replied(const ev_view *view, const ev_head *head,
                                                const unsigned char *payload, ev_out *out) {
    work_verify_replied event;
    memcpy(&event, payload, sizeof event);
    landmark_check_on_verify_replied(view, head, &event, out);
}

static void landmark_check_thunk_clock_tick(const ev_view *view, const ev_head *head,
                                            const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    landmark_check_on_clock_tick(view, head, &event, out);
}

static void landmark_check_thunk_tick(const ev_view *view, const ev_head *head,
                                      const unsigned char *payload, ev_out *out) {
    work_tick event;
    memcpy(&event, payload, sizeof event);
    landmark_check_on_tick(view, head, &event, out);
}

static void landmark_check_evt_thunk_playbook(void *state, const ev_head *head,
                                                const unsigned char *payload) {
    work_playbook_loaded event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    landmark_check_evt_on_playbook(state, head, &event, tail);
}

static void landmark_check_evt_thunk_request(void *state, const ev_head *head,
                                               const unsigned char *payload) {
    work_guest_landmark_wanted event;
    memcpy(&event, payload, sizeof event);
    landmark_check_evt_on_request(state, head, &event);
}

static void landmark_check_evt_thunk_screen_frame(void *state, const ev_head *head,
                                                    const unsigned char *payload) {
    work_guest_screen_frame event;
    memcpy(&event, payload, sizeof event);
    landmark_check_evt_on_screen_frame(state, head, &event);
}

static void landmark_check_evt_thunk_screen_refused(void *state, const ev_head *head,
                                                      const unsigned char *payload) {
    work_guest_screen_refused event;
    memcpy(&event, payload, sizeof event);
    landmark_check_evt_on_screen_refused(state, head, &event);
}

static void landmark_check_evt_thunk_verify_replied(void *state, const ev_head *head,
                                                      const unsigned char *payload) {
    work_verify_replied event;
    memcpy(&event, payload, sizeof event);
    landmark_check_evt_on_verify_replied(state, head, &event);
}

static void landmark_check_evt_thunk_timeout_set(void *state, const ev_head *head,
                                                   const unsigned char *payload) {
    work_verify_timeout_set event;
    memcpy(&event, payload, sizeof event);
    landmark_check_evt_on_timeout_set(state, head, &event);
}

static void landmark_check_evt_thunk_run_started(void *state, const ev_head *head,
                                                   const unsigned char *payload) {
    work_run_started event;
    memcpy(&event, payload, sizeof event);
    landmark_check_evt_on_run_started(state, head, &event);
}

static void landmark_check_evt_thunk_run_ended(void *state, const ev_head *head,
                                                 const unsigned char *payload) {
    work_run_ended event;
    memcpy(&event, payload, sizeof event);
    landmark_check_evt_on_run_ended(state, head, &event);
}

static void landmark_check_evt_thunk_console_locked(void *state, const ev_head *head,
                                                      const unsigned char *payload) {
    work_guest_console_locked event;
    memcpy(&event, payload, sizeof event);
    landmark_check_evt_on_console_locked(state, head, &event);
}

static void landmark_check_evt_thunk_console_unlocked(void *state, const ev_head *head,
                                                        const unsigned char *payload) {
    guest_console_unlocked event;
    memcpy(&event, payload, sizeof event);
    landmark_check_evt_on_console_unlocked(state, head, &event);
}

static void landmark_check_evt_thunk_clock_tick(void *state, const ev_head *head,
                                                  const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    landmark_check_evt_on_clock_tick(state, head, &event);
}

static void landmark_check_evt_thunk_clock_wake(void *state, const ev_head *head,
                                                  const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    landmark_check_evt_on_clock_wake(state, head, &event);
}

static void landmark_check_evt_thunk_tick(void *state, const ev_head *head,
                                            const unsigned char *payload) {
    work_tick event;
    memcpy(&event, payload, sizeof event);
    landmark_check_evt_on_tick(state, head, &event);
}

static void landmark_check_evt_thunk_started(void *state, const ev_head *head,
                                               const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    landmark_check_evt_on_started(state, head, &event);
}

static const ev_emit landmark_check_request_emits[] = {
    {.kind = WORK_GUEST_SCREEN_WANTED, .most = 1, .entry = &work_guest_screen_wanted_entry},
    {.kind = WORK_GUEST_LANDMARK_CHECKED, .most = 1, .entry = &work_guest_landmark_checked_entry},
};

static const ev_emit landmark_check_playbook_emits[] = {
    {.kind = WORK_GUEST_SCREEN_WANTED, .most = 1, .entry = &work_guest_screen_wanted_entry},
    {.kind = WORK_GUEST_LANDMARK_CHECKED, .most = 1, .entry = &work_guest_landmark_checked_entry},
};

static const ev_emit landmark_check_frame_emits[] = {
    {.kind = WORK_VERIFY_ASKED, .most = 1, .entry = &work_verify_asked_entry},
    {.kind = LANDMARK_CHECK_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit landmark_check_refused_emits[] = {
    {.kind = WORK_GUEST_LANDMARK_CHECKED, .most = 1, .entry = &work_guest_landmark_checked_entry},
};

static const ev_emit landmark_check_replied_emits[] = {
    {.kind = WORK_GUEST_LANDMARK_CHECKED, .most = 1, .entry = &work_guest_landmark_checked_entry},
};

static const ev_emit landmark_check_clock_emits[] = {
    {.kind = WORK_GUEST_LANDMARK_CHECKED, .most = 1, .entry = &work_guest_landmark_checked_entry},
    {.kind = LANDMARK_CHECK_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit landmark_check_tick_emits[] = {
    {.kind = WORK_GUEST_LANDMARK_CHECKED, .most = 1, .entry = &work_guest_landmark_checked_entry},
};

static const ev_handler landmark_check_handlers[] = {
    {.kind = WORK_GUEST_LANDMARK_WANTED, .least = sizeof(work_guest_landmark_wanted),
     .entry = &work_guest_landmark_wanted_entry, .handle = landmark_check_thunk_request,
     .emits = landmark_check_request_emits,
     .emit_count = sizeof landmark_check_request_emits / sizeof landmark_check_request_emits[0]},
    {.kind = WORK_PLAYBOOK_LOADED, .least = sizeof(work_playbook_loaded),
     .entry = &work_playbook_loaded_entry, .handle = landmark_check_thunk_playbook,
     .emits = landmark_check_playbook_emits,
     .emit_count = sizeof landmark_check_playbook_emits / sizeof landmark_check_playbook_emits[0]},
    {.kind = WORK_GUEST_SCREEN_FRAME, .least = sizeof(work_guest_screen_frame),
     .entry = &work_guest_screen_frame_entry, .handle = landmark_check_thunk_screen_frame,
     .emits = landmark_check_frame_emits,
     .emit_count = sizeof landmark_check_frame_emits / sizeof landmark_check_frame_emits[0]},
    {.kind = WORK_GUEST_SCREEN_REFUSED, .least = sizeof(work_guest_screen_refused),
     .entry = &work_guest_screen_refused_entry, .handle = landmark_check_thunk_screen_refused,
     .emits = landmark_check_refused_emits,
     .emit_count = sizeof landmark_check_refused_emits / sizeof landmark_check_refused_emits[0]},
    {.kind = WORK_VERIFY_REPLIED, .least = sizeof(work_verify_replied),
     .entry = &work_verify_replied_entry, .handle = landmark_check_thunk_verify_replied,
     .emits = landmark_check_replied_emits,
     .emit_count = sizeof landmark_check_replied_emits / sizeof landmark_check_replied_emits[0]},
    {.kind = LANDMARK_CHECK_SLOT_CLOCK_TICK, .least = sizeof(clock_tick),
     .entry = &clock_tick_entry, .handle = landmark_check_thunk_clock_tick,
     .emits = landmark_check_clock_emits,
     .emit_count = sizeof landmark_check_clock_emits / sizeof landmark_check_clock_emits[0]},
    {.kind = WORK_TICK, .least = sizeof(work_tick),
     .entry = &work_tick_entry, .handle = landmark_check_thunk_tick,
     .emits = landmark_check_tick_emits,
     .emit_count = sizeof landmark_check_tick_emits / sizeof landmark_check_tick_emits[0]},
};

static const ev_fold landmark_check_evt_folds[] = {
    {.kind = WORK_PLAYBOOK_LOADED, .least = sizeof(work_playbook_loaded),
     .entry = &work_playbook_loaded_entry, .fold = landmark_check_evt_thunk_playbook},
    {.kind = WORK_GUEST_LANDMARK_WANTED, .least = sizeof(work_guest_landmark_wanted),
     .entry = &work_guest_landmark_wanted_entry, .fold = landmark_check_evt_thunk_request},
    {.kind = WORK_GUEST_SCREEN_FRAME, .least = sizeof(work_guest_screen_frame),
     .entry = &work_guest_screen_frame_entry, .fold = landmark_check_evt_thunk_screen_frame},
    {.kind = WORK_GUEST_SCREEN_REFUSED, .least = sizeof(work_guest_screen_refused),
     .entry = &work_guest_screen_refused_entry, .fold = landmark_check_evt_thunk_screen_refused},
    {.kind = WORK_VERIFY_REPLIED, .least = sizeof(work_verify_replied),
     .entry = &work_verify_replied_entry, .fold = landmark_check_evt_thunk_verify_replied},
    {.kind = WORK_VERIFY_TIMEOUT_SET, .least = sizeof(work_verify_timeout_set),
     .entry = &work_verify_timeout_set_entry, .fold = landmark_check_evt_thunk_timeout_set},
    {.kind = WORK_RUN_STARTED, .least = sizeof(work_run_started),
     .entry = &work_run_started_entry, .fold = landmark_check_evt_thunk_run_started},
    {.kind = WORK_RUN_ENDED, .least = sizeof(work_run_ended),
     .entry = &work_run_ended_entry, .fold = landmark_check_evt_thunk_run_ended},
    {.kind = WORK_GUEST_CONSOLE_LOCKED, .least = sizeof(work_guest_console_locked),
     .entry = &work_guest_console_locked_entry, .fold = landmark_check_evt_thunk_console_locked},
    {.kind = LANDMARK_CHECK_SLOT_CONSOLE_UNLOCKED, .least = sizeof(guest_console_unlocked),
     .entry = &guest_console_unlocked_entry, .fold = landmark_check_evt_thunk_console_unlocked},
    {.kind = LANDMARK_CHECK_SLOT_CLOCK_TICK, .least = sizeof(clock_tick),
     .entry = &clock_tick_entry, .fold = landmark_check_evt_thunk_clock_tick},
    {.kind = LANDMARK_CHECK_SLOT_CLOCK_WAKE, .least = sizeof(clock_wake),
     .entry = &clock_wake_entry, .fold = landmark_check_evt_thunk_clock_wake},
    {.kind = WORK_TICK, .least = sizeof(work_tick),
     .entry = &work_tick_entry, .fold = landmark_check_evt_thunk_tick},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started),
     .entry = &ev_rt_started_entry, .fold = landmark_check_evt_thunk_started},
};

static const ev_entry *const landmark_check_slots[] = {
    &clock_tick_entry,
    &clock_wake_entry,
    &guest_console_unlocked_entry,
};

static const ev_selector landmark_check_selectors[] = {
    {.name = "work.landmark_check", .offset = 0, .bytes = sizeof(landmark_check_state),
     .folds = landmark_check_evt_folds,
     .fold_count = sizeof landmark_check_evt_folds / sizeof landmark_check_evt_folds[0]},
};

static const ev_read landmark_check_reads[] = {
    {.selector = "work.landmark_check", .bytes = sizeof(landmark_check_state)},
};

const ev_module landmark_check_module = {
    .name = "work.landmark_check",
    .handlers = landmark_check_handlers,
    .handler_count = sizeof landmark_check_handlers / sizeof landmark_check_handlers[0],
    .reads = landmark_check_reads,
    .read_count = sizeof landmark_check_reads / sizeof landmark_check_reads[0],
    .selectors = landmark_check_selectors,
    .selector_count = sizeof landmark_check_selectors / sizeof landmark_check_selectors[0],
    .slots = landmark_check_slots,
    .slot_count = sizeof landmark_check_slots / sizeof landmark_check_slots[0],
    .state_bytes = sizeof(landmark_check_state),
};

const landmark_check_state *landmark_check_read_state(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(landmark_check_state));
}

bool landmark_check_emit_checked(ev_out *out, const work_guest_landmark_checked *event) {
    unsigned char *payload = ev_reserve(out, WORK_GUEST_LANDMARK_CHECKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool landmark_check_emit_screen_wanted(ev_out *out, const work_guest_screen_wanted *event) {
    unsigned char *payload = ev_reserve(out, WORK_GUEST_SCREEN_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool landmark_check_emit_verify_asked(ev_out *out, const work_verify_asked *event) {
    unsigned char *payload = ev_reserve(out, WORK_VERIFY_ASKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
