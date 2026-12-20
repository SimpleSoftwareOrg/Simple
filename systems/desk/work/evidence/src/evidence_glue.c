#include <string.h>

#include "systems/desk/work/evidence/src/evidence_internal.h"

static void evidence_thunk_tick(const ev_view *view, const ev_head *head,
                                const unsigned char *payload, ev_out *out) {
    work_tick event;
    memcpy(&event, payload, sizeof event);
    evidence_on_tick(view, head, &event, out);
}

static void evidence_thunk_clock_tick(const ev_view *view, const ev_head *head,
                                      const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    evidence_on_clock_tick(view, head, &event, out);
}

static void evidence_state_thunk_playbook(void *state, const ev_head *head, const unsigned char *payload) {
    work_playbook_loaded event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    evidence_state_on_playbook(state, head, &event, tail);
}

static void evidence_state_thunk_step_classes(void *state, const ev_head *head, const unsigned char *payload) {
    work_step_classes_set event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    evidence_state_on_step_classes(state, head, &event, tail);
}

static void evidence_state_thunk_retention(void *state, const ev_head *head, const unsigned char *payload) {
    work_retention_set event;
    memcpy(&event, payload, sizeof event);
    evidence_state_on_retention(state, head, &event);
}

static void evidence_state_thunk_run_started(void *state, const ev_head *head, const unsigned char *payload) {
    work_run_started event;
    memcpy(&event, payload, sizeof event);
    evidence_state_on_run_started(state, head, &event);
}

static void evidence_state_thunk_step_started(void *state, const ev_head *head, const unsigned char *payload) {
    work_step_started event;
    memcpy(&event, payload, sizeof event);
    evidence_state_on_step_started(state, head, &event);
}

static void evidence_state_thunk_step_ended(void *state, const ev_head *head, const unsigned char *payload) {
    work_step_ended event;
    memcpy(&event, payload, sizeof event);
    evidence_state_on_step_ended(state, head, &event);
}

static void evidence_state_thunk_verify_asked(void *state, const ev_head *head, const unsigned char *payload) {
    work_verify_asked event;
    memcpy(&event, payload, sizeof event);
    evidence_state_on_verify_asked(state, head, &event);
}

static void evidence_state_thunk_verify_answered(void *state, const ev_head *head, const unsigned char *payload) {
    work_verify_answered event;
    memcpy(&event, payload, sizeof event);
    evidence_state_on_verify_answered(state, head, &event);
}

static void evidence_state_thunk_verify_replied(void *state, const ev_head *head, const unsigned char *payload) {
    work_verify_replied event;
    memcpy(&event, payload, sizeof event);
    evidence_state_on_verify_replied(state, head, &event);
}

static void evidence_state_thunk_readback_started(void *state, const ev_head *head, const unsigned char *payload) {
    work_readback_started event;
    memcpy(&event, payload, sizeof event);
    evidence_state_on_readback_started(state, head, &event);
}

static void evidence_state_thunk_readback_ended(void *state, const ev_head *head, const unsigned char *payload) {
    work_readback_ended event;
    memcpy(&event, payload, sizeof event);
    evidence_state_on_readback_ended(state, head, &event);
}

static void evidence_state_thunk_verify_usage(void *state, const ev_head *head, const unsigned char *payload) {
    work_verify_usage event;
    memcpy(&event, payload, sizeof event);
    evidence_state_on_verify_usage(state, head, &event);
}

static void evidence_state_thunk_run_ended(void *state, const ev_head *head, const unsigned char *payload) {
    work_run_ended event;
    memcpy(&event, payload, sizeof event);
    evidence_state_on_run_ended(state, head, &event);
}

static void evidence_state_thunk_frame_removed(void *state, const ev_head *head, const unsigned char *payload) {
    work_frame_removed event;
    memcpy(&event, payload, sizeof event);
    evidence_state_on_frame_removed(state, head, &event);
}

static void evidence_state_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    work_tick event;
    memcpy(&event, payload, sizeof event);
    evidence_state_on_tick(state, head, &event);
}

static void evidence_state_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    evidence_state_on_clock_tick(state, head, &event);
}

static void evidence_state_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    evidence_state_on_clock_wake(state, head, &event);
}

static void evidence_state_thunk_screen_frame(void *state, const ev_head *head, const unsigned char *payload) {
    guest_screen_frame event;
    memcpy(&event, payload, sizeof event);
    evidence_state_on_screen_frame(state, head, &event);
}

static const ev_entry *const evidence_slots[] = {
    &guest_screen_frame_entry,
    &clock_tick_entry,
    &clock_wake_entry,
};

static const ev_emit evidence_tick_emits[] = {
    {.kind = WORK_FRAME_REMOVED, .most = EVIDENCE_MAX_SWEEP_PER_TICK, .entry = &work_frame_removed_entry},
};

static const ev_emit evidence_clock_tick_emits[] = {
    {.kind = WORK_FRAME_REMOVED, .most = EVIDENCE_MAX_SWEEP_PER_TICK, .entry = &work_frame_removed_entry},
    {.kind = EVIDENCE_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler evidence_handlers[] = {
    {.kind = WORK_TICK, .least = sizeof(work_tick),
     .entry = &work_tick_entry, .handle = evidence_thunk_tick,
     .emits = evidence_tick_emits, .emit_count = sizeof evidence_tick_emits / sizeof evidence_tick_emits[0]},
    {.kind = EVIDENCE_SLOT_CLOCK_TICK, .least = sizeof(clock_tick),
     .entry = &clock_tick_entry, .handle = evidence_thunk_clock_tick,
     .emits = evidence_clock_tick_emits,
     .emit_count = sizeof evidence_clock_tick_emits / sizeof evidence_clock_tick_emits[0]},
};

static const ev_fold evidence_state_folds[] = {
    {.kind = WORK_PLAYBOOK_LOADED, .least = sizeof(work_playbook_loaded),
     .entry = &work_playbook_loaded_entry, .fold = evidence_state_thunk_playbook},
    {.kind = WORK_STEP_CLASSES_SET, .least = sizeof(work_step_classes_set),
     .entry = &work_step_classes_set_entry, .fold = evidence_state_thunk_step_classes},
    {.kind = WORK_RETENTION_SET, .least = sizeof(work_retention_set),
     .entry = &work_retention_set_entry, .fold = evidence_state_thunk_retention},
    {.kind = WORK_RUN_STARTED, .least = sizeof(work_run_started),
     .entry = &work_run_started_entry, .fold = evidence_state_thunk_run_started},
    {.kind = WORK_STEP_STARTED, .least = sizeof(work_step_started),
     .entry = &work_step_started_entry, .fold = evidence_state_thunk_step_started},
    {.kind = WORK_STEP_ENDED, .least = sizeof(work_step_ended),
     .entry = &work_step_ended_entry, .fold = evidence_state_thunk_step_ended},
    {.kind = WORK_VERIFY_ASKED, .least = sizeof(work_verify_asked),
     .entry = &work_verify_asked_entry, .fold = evidence_state_thunk_verify_asked},
    {.kind = WORK_VERIFY_ANSWERED, .least = sizeof(work_verify_answered),
     .entry = &work_verify_answered_entry, .fold = evidence_state_thunk_verify_answered},
    {.kind = WORK_VERIFY_REPLIED, .least = sizeof(work_verify_replied),
     .entry = &work_verify_replied_entry, .fold = evidence_state_thunk_verify_replied},
    {.kind = WORK_READBACK_STARTED, .least = sizeof(work_readback_started),
     .entry = &work_readback_started_entry, .fold = evidence_state_thunk_readback_started},
    {.kind = WORK_READBACK_ENDED, .least = sizeof(work_readback_ended),
     .entry = &work_readback_ended_entry, .fold = evidence_state_thunk_readback_ended},
    {.kind = WORK_VERIFY_USAGE, .least = sizeof(work_verify_usage),
     .entry = &work_verify_usage_entry, .fold = evidence_state_thunk_verify_usage},
    {.kind = WORK_RUN_ENDED, .least = sizeof(work_run_ended),
     .entry = &work_run_ended_entry, .fold = evidence_state_thunk_run_ended},
    {.kind = WORK_FRAME_REMOVED, .least = sizeof(work_frame_removed),
     .entry = &work_frame_removed_entry, .fold = evidence_state_thunk_frame_removed},
    {.kind = WORK_TICK, .least = sizeof(work_tick),
     .entry = &work_tick_entry, .fold = evidence_state_thunk_tick},
    {.kind = EVIDENCE_SLOT_CLOCK_TICK, .least = sizeof(clock_tick),
     .entry = &clock_tick_entry, .fold = evidence_state_thunk_clock_tick},
    {.kind = EVIDENCE_SLOT_CLOCK_WAKE, .least = sizeof(clock_wake),
     .entry = &clock_wake_entry, .fold = evidence_state_thunk_clock_wake},
    {.kind = EVIDENCE_SLOT_SCREEN_FRAME, .least = sizeof(guest_screen_frame),
     .entry = &guest_screen_frame_entry, .fold = evidence_state_thunk_screen_frame},
};

static const ev_selector evidence_selectors[] = {
    {.name = "work.evidence", .offset = 0, .bytes = sizeof(evidence_state),
     .folds = evidence_state_folds, .fold_count = sizeof evidence_state_folds / sizeof evidence_state_folds[0]},
};

static const ev_read evidence_reads[] = {
    {.selector = "work.evidence", .bytes = sizeof(evidence_state)},
};

const ev_module evidence_module = {
    .name = "work.evidence",
    .handlers = evidence_handlers,
    .handler_count = sizeof evidence_handlers / sizeof evidence_handlers[0],
    .reads = evidence_reads,
    .read_count = sizeof evidence_reads / sizeof evidence_reads[0],
    .selectors = evidence_selectors,
    .selector_count = sizeof evidence_selectors / sizeof evidence_selectors[0],
    .slots = evidence_slots,
    .slot_count = sizeof evidence_slots / sizeof evidence_slots[0],
    .state_bytes = sizeof(evidence_state),
};

const evidence_state *evidence_read_state(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(evidence_state));
}

bool evidence_emit_frame_removed(ev_out *out, const work_frame_removed *event) {
    unsigned char *payload = ev_reserve(out, WORK_FRAME_REMOVED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
