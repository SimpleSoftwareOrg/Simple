#include <string.h>

#include "systems/desk/work/verify_client/src/verify_client_internal.h"

static void verify_client_thunk_ask(const ev_view *view, const ev_head *head,
                                    const unsigned char *payload, ev_out *out) {
    work_verify_asked event;
    memcpy(&event, payload, sizeof event);
    verify_client_on_ask(view, head, &event, out);
}

static void verify_client_thunk_preview_ask(const ev_view *view, const ev_head *head,
                                            const unsigned char *payload, ev_out *out) {
    work_preview_asked event;
    memcpy(&event, payload, sizeof event);
    verify_client_on_preview_ask(view, head, &event, out);
}

static void verify_client_thunk_go(const ev_view *view, const ev_head *head,
                                   const unsigned char *payload, ev_out *out) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    verify_client_on_go(view, head, &event, out);
}

static void verify_client_thunk_answered(const ev_view *view, const ev_head *head,
                                         const unsigned char *payload, ev_out *out) {
    outcall_answered_blobs event;
    memcpy(&event, payload, sizeof event);
    verify_client_on_answered(view, head, &event, out);
}

static void verify_client_thunk_framecheck_done(const ev_view *view, const ev_head *head,
                                                const unsigned char *payload, ev_out *out) {
    framecheck_done event;
    memcpy(&event, payload, sizeof event);
    verify_client_on_framecheck_done(view, head, &event, out);
}

static void verify_client_state_thunk_verify_asked(void *state, const ev_head *head, const unsigned char *payload) {
    work_verify_asked event;
    memcpy(&event, payload, sizeof event);
    verify_client_state_on_verify_asked(state, head, &event);
}

static void verify_client_state_thunk_preview_asked(void *state, const ev_head *head, const unsigned char *payload) {
    work_preview_asked event;
    memcpy(&event, payload, sizeof event);
    verify_client_state_on_preview_asked(state, head, &event);
}

static void verify_client_state_thunk_timeout_set(void *state, const ev_head *head, const unsigned char *payload) {
    work_verify_timeout_set event;
    memcpy(&event, payload, sizeof event);
    verify_client_state_on_timeout_set(state, head, &event);
}

static void verify_client_state_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    verify_client_state_on_clock_tick(state, head, &event);
}

static void verify_client_state_thunk_want(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_want event;
    memcpy(&event, payload, sizeof event);
    verify_client_state_on_want(state, head, &event);
}

static void verify_client_state_thunk_go(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_go event;
    memcpy(&event, payload, sizeof event);
    verify_client_state_on_go(state, head, &event);
}

static void verify_client_state_thunk_answered(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_answered_blobs event;
    memcpy(&event, payload, sizeof event);
    verify_client_state_on_answered(state, head, &event);
}

static void verify_client_state_thunk_done(void *state, const ev_head *head, const unsigned char *payload) {
    outcall_done event;
    memcpy(&event, payload, sizeof event);
    verify_client_state_on_done(state, head, &event);
}

static void verify_client_state_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    verify_client_state_on_started(state, head, &event);
}

static void verify_client_state_thunk_framecheck_done(void *state, const ev_head *head,
                                                      const unsigned char *payload) {
    framecheck_done event;
    memcpy(&event, payload, sizeof event);
    verify_client_state_on_framecheck_done(state, head, &event);
}

static void verify_client_state_thunk_run_started(void *state, const ev_head *head,
                                                  const unsigned char *payload) {
    work_run_started event;
    memcpy(&event, payload, sizeof event);
    verify_client_state_on_run_started(state, head, &event);
}

static void verify_client_state_thunk_screen_checks(void *state, const ev_head *head,
                                                    const unsigned char *payload) {
    work_screen_checks_loaded event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    verify_client_state_on_screen_checks(state, head, &event, tail);
}

static void verify_client_state_thunk_control_checks(void *state, const ev_head *head,
                                                     const unsigned char *payload) {
    work_control_checks_loaded event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    verify_client_state_on_control_checks(state, head, &event, tail);
}

static void verify_client_state_thunk_screen_frame(void *state, const ev_head *head,
                                                   const unsigned char *payload) {
    work_guest_screen_frame event;
    memcpy(&event, payload, sizeof event);
    verify_client_state_on_screen_frame(state, head, &event);
}

static void verify_client_state_thunk_playbook(void *state, const ev_head *head,
                                               const unsigned char *payload) {
    work_playbook_loaded event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    verify_client_state_on_playbook(state, head, &event, tail);
}

static void verify_client_state_thunk_landmark_wanted(void *state, const ev_head *head,
                                                      const unsigned char *payload) {
    work_guest_landmark_wanted event;
    memcpy(&event, payload, sizeof event);
    verify_client_state_on_landmark_wanted(state, head, &event);
}

static void verify_client_state_thunk_verify_replied(void *state, const ev_head *head,
                                                     const unsigned char *payload) {
    work_verify_replied event;
    memcpy(&event, payload, sizeof event);
    verify_client_state_on_verify_replied(state, head, &event);
}

static void verify_client_state_thunk_console_lock_closed(void *state, const ev_head *head,
                                                          const unsigned char *payload) {
    work_guest_console_locked event;
    memcpy(&event, payload, sizeof event);
    verify_client_state_on_console_lock_closed(state, head, &event);
}

static void verify_client_state_thunk_unlock_cleared(void *state, const ev_head *head,
                                                     const unsigned char *payload) {
    guest_console_unlocked event;
    memcpy(&event, payload, sizeof event);
    verify_client_state_on_unlock_cleared(state, head, &event);
}

static void verify_client_state_thunk_refusal_cleared(void *state, const ev_head *head,
                                                      const unsigned char *payload) {
    work_guest_screen_refused event;
    memcpy(&event, payload, sizeof event);
    verify_client_state_on_refusal_cleared(state, head, &event);
}

static void verify_client_state_thunk_work_tick(void *state, const ev_head *head,
                                                const unsigned char *payload) {
    work_tick event;
    memcpy(&event, payload, sizeof event);
    verify_client_state_on_work_tick(state, head, &event);
}

static const ev_emit verify_client_ask_emits[] = {
    {.kind = WORK_OUTCALL_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = WORK_FRAMECHECK_WANTED, .most = 1, .entry = &framecheck_wanted_entry},
};

static const ev_emit verify_client_frame_done_emits[] = {
    {.kind = WORK_FRAMECHECK_WANTED, .most = 1, .entry = &framecheck_wanted_entry},
    {.kind = WORK_OUTCALL_WANT, .most = 1, .entry = &outcall_want_entry},
    {.kind = WORK_VERIFY_REPLIED, .most = 1, .entry = &work_verify_replied_entry},
};

static const ev_emit verify_client_go_emits[] = {
    {.kind = WORK_OUTCALL_REQUEST_BLOBS, .most = 1, .entry = &outcall_request_blobs_entry},
    {.kind = WORK_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_emit verify_client_answered_emits[] = {
    {.kind = WORK_VERIFY_REPLIED, .most = 1, .entry = &work_verify_replied_entry},
    {.kind = WORK_VERIFY_USAGE, .most = 1, .entry = &work_verify_usage_entry},
    {.kind = WORK_OUTCALL_RESULT, .most = 1, .entry = &outcall_result_entry},
};

static const ev_handler verify_client_handlers[] = {
    {.kind = WORK_VERIFY_ASKED, .least = sizeof(work_verify_asked), .entry = &work_verify_asked_entry,
     .handle = verify_client_thunk_ask, .emits = verify_client_ask_emits,
     .emit_count = sizeof verify_client_ask_emits / sizeof verify_client_ask_emits[0]},
    {.kind = WORK_PREVIEW_ASKED, .least = sizeof(work_preview_asked), .entry = &work_preview_asked_entry,
     .handle = verify_client_thunk_preview_ask, .emits = verify_client_ask_emits,
     .emit_count = sizeof verify_client_ask_emits / sizeof verify_client_ask_emits[0]},
    {.kind = WORK_OUTCALL_GO, .least = sizeof(outcall_go), .entry = &outcall_go_entry,
     .handle = verify_client_thunk_go, .emits = verify_client_go_emits,
     .emit_count = sizeof verify_client_go_emits / sizeof verify_client_go_emits[0]},
    {.kind = WORK_OUTCALL_ANSWERED_BLOBS, .least = sizeof(outcall_answered_blobs),
     .entry = &outcall_answered_blobs_entry, .handle = verify_client_thunk_answered,
     .emits = verify_client_answered_emits,
     .emit_count = sizeof verify_client_answered_emits / sizeof verify_client_answered_emits[0]},
    {.kind = WORK_FRAMECHECK_DONE, .least = sizeof(framecheck_done), .entry = &framecheck_done_entry,
     .handle = verify_client_thunk_framecheck_done, .emits = verify_client_frame_done_emits,
     .emit_count = sizeof verify_client_frame_done_emits / sizeof verify_client_frame_done_emits[0]},
};

static const ev_fold verify_client_state_folds[] = {
    {.kind = WORK_VERIFY_ASKED, .least = sizeof(work_verify_asked),
     .entry = &work_verify_asked_entry, .fold = verify_client_state_thunk_verify_asked},
    {.kind = WORK_PREVIEW_ASKED, .least = sizeof(work_preview_asked),
     .entry = &work_preview_asked_entry, .fold = verify_client_state_thunk_preview_asked},
    {.kind = WORK_VERIFY_TIMEOUT_SET, .least = sizeof(work_verify_timeout_set),
     .entry = &work_verify_timeout_set_entry, .fold = verify_client_state_thunk_timeout_set},
    {.kind = WORK_CLOCK_TICK, .least = sizeof(clock_tick),
     .entry = &clock_tick_entry, .fold = verify_client_state_thunk_clock_tick},
    {.kind = WORK_OUTCALL_WANT, .least = sizeof(outcall_want),
     .entry = &outcall_want_entry, .fold = verify_client_state_thunk_want},
    {.kind = WORK_OUTCALL_GO, .least = sizeof(outcall_go),
     .entry = &outcall_go_entry, .fold = verify_client_state_thunk_go},
    {.kind = WORK_OUTCALL_ANSWERED_BLOBS, .least = sizeof(outcall_answered_blobs),
     .entry = &outcall_answered_blobs_entry, .fold = verify_client_state_thunk_answered},
    {.kind = WORK_OUTCALL_DONE, .least = sizeof(outcall_done),
     .entry = &outcall_done_entry, .fold = verify_client_state_thunk_done},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started),
     .entry = &ev_rt_started_entry, .fold = verify_client_state_thunk_started},
    {.kind = WORK_FRAMECHECK_DONE, .least = sizeof(framecheck_done),
     .entry = &framecheck_done_entry, .fold = verify_client_state_thunk_framecheck_done},
    {.kind = WORK_RUN_STARTED, .least = sizeof(work_run_started),
     .entry = &work_run_started_entry, .fold = verify_client_state_thunk_run_started},
    {.kind = WORK_SCREEN_CHECKS_LOADED, .least = sizeof(work_screen_checks_loaded),
     .entry = &work_screen_checks_loaded_entry, .fold = verify_client_state_thunk_screen_checks},
    {.kind = WORK_CONTROL_CHECKS_LOADED, .least = sizeof(work_control_checks_loaded),
     .entry = &work_control_checks_loaded_entry, .fold = verify_client_state_thunk_control_checks},
    {.kind = WORK_GUEST_SCREEN_FRAME, .least = sizeof(work_guest_screen_frame),
     .entry = &work_guest_screen_frame_entry, .fold = verify_client_state_thunk_screen_frame},
    {.kind = WORK_PLAYBOOK_LOADED, .least = sizeof(work_playbook_loaded),
     .entry = &work_playbook_loaded_entry, .fold = verify_client_state_thunk_playbook},
    {.kind = WORK_GUEST_LANDMARK_WANTED, .least = sizeof(work_guest_landmark_wanted),
     .entry = &work_guest_landmark_wanted_entry, .fold = verify_client_state_thunk_landmark_wanted},
    {.kind = WORK_VERIFY_REPLIED, .least = sizeof(work_verify_replied),
     .entry = &work_verify_replied_entry, .fold = verify_client_state_thunk_verify_replied},
    {.kind = WORK_GUEST_CONSOLE_LOCKED, .least = sizeof(work_guest_console_locked),
     .entry = &work_guest_console_locked_entry, .fold = verify_client_state_thunk_console_lock_closed},
    {.kind = VERIFY_CLIENT_SLOT_CONSOLE_UNLOCKED, .least = sizeof(guest_console_unlocked),
     .entry = &guest_console_unlocked_entry, .fold = verify_client_state_thunk_unlock_cleared},
    {.kind = WORK_GUEST_SCREEN_REFUSED, .least = sizeof(work_guest_screen_refused),
     .entry = &work_guest_screen_refused_entry, .fold = verify_client_state_thunk_refusal_cleared},
    {.kind = WORK_TICK, .least = sizeof(work_tick),
     .entry = &work_tick_entry, .fold = verify_client_state_thunk_work_tick},
};

static const ev_selector verify_client_selectors[] = {
    {.name = "work.verify_client", .offset = 0u, .bytes = sizeof(verify_client_state),
     .folds = verify_client_state_folds,
     .fold_count = sizeof verify_client_state_folds / sizeof verify_client_state_folds[0]},
};

static const ev_read verify_client_reads[] = {
    {.selector = "work.verify_client", .bytes = sizeof(verify_client_state)},
};

static const ev_entry *const verify_client_slots[] = {
    &guest_console_unlocked_entry,
};

const ev_module verify_client_module = {
    .name = "work.verify_client",
    .handlers = verify_client_handlers,
    .handler_count = sizeof verify_client_handlers / sizeof verify_client_handlers[0],
    .reads = verify_client_reads,
    .read_count = sizeof verify_client_reads / sizeof verify_client_reads[0],
    .selectors = verify_client_selectors,
    .selector_count = sizeof verify_client_selectors / sizeof verify_client_selectors[0],
    .slots = verify_client_slots,
    .slot_count = sizeof verify_client_slots / sizeof verify_client_slots[0],
    .state_bytes = sizeof(verify_client_state),
    .scratch_bytes = VERIFY_CLIENT_SCRATCH_BYTES,
};

const verify_client_state *verify_client_read_state(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(verify_client_state));
}

bool verify_client_emit_want(ev_out *out, const outcall_want *event) {
    unsigned char *payload = ev_reserve(out, WORK_OUTCALL_WANT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool verify_client_emit_result(ev_out *out, const outcall_result *event) {
    unsigned char *payload = ev_reserve(out, WORK_OUTCALL_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *verify_client_emit_request_blobs(ev_out *out, const outcall_request_blobs *event,
                                                uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, WORK_OUTCALL_REQUEST_BLOBS,
                                        OUTCALL_REQUEST_BLOBS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool verify_client_emit_replied(ev_out *out, const work_verify_replied *event) {
    unsigned char *payload = ev_reserve(out, WORK_VERIFY_REPLIED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool verify_client_emit_usage(ev_out *out, const work_verify_usage *event) {
    unsigned char *payload = ev_reserve(out, WORK_VERIFY_USAGE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool verify_client_emit_framecheck_wanted(ev_out *out, const framecheck_wanted *event) {
    unsigned char *payload = ev_reserve(out, WORK_FRAMECHECK_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
