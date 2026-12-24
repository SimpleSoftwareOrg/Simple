#include <stddef.h>
#include <string.h>

#include "systems/desk/work/run/src/run_glue.h"

static void run_thunk_playbook(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_playbook_loaded event; memcpy(&event, payload, sizeof event); run_on_playbook(view, head, &event, out);
}
static void run_thunk_playbook_mods(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_playbook_mods_set event; memcpy(&event, payload, sizeof event); run_on_playbook_mods(view, head, &event, out);
}
static void run_thunk_start_allowed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_site_start_allowed event; memcpy(&event, payload, sizeof event); run_on_start_allowed(view, head, &event, out);
}
static void run_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_tick event; memcpy(&event, payload, sizeof event); run_on_tick(view, head, &event, out);
}
static void run_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event; memcpy(&event, payload, sizeof event); run_on_clock_tick(view, head, &event, out);
}
static void run_thunk_screen_frame(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_guest_screen_frame event; memcpy(&event, payload, sizeof event); run_on_screen_frame(view, head, &event, out);
}
static void run_thunk_verify_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_verify_answered event; memcpy(&event, payload, sizeof event); run_on_verify_answered(view, head, &event, out);
}
static void run_thunk_verify_replied(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_verify_replied event; memcpy(&event, payload, sizeof event); run_on_verify_replied(view, head, &event, out);
}
static void run_thunk_preview_ended(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_preview_ended event; memcpy(&event, payload, sizeof event); run_on_preview_ended(view, head, &event, out);
}
static void run_thunk_readback_ended(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_readback_ended event; memcpy(&event, payload, sizeof event); run_on_readback_ended(view, head, &event, out);
}
static void run_thunk_console_locked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_guest_console_locked event; memcpy(&event, payload, sizeof event); run_on_console_locked(view, head, &event, out);
}
static void run_thunk_input_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_guest_input_refused event; memcpy(&event, payload, sizeof event); run_on_input_refused(view, head, &event, out);
}
static void run_thunk_screen_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_guest_screen_refused event; memcpy(&event, payload, sizeof event); run_on_screen_refused(view, head, &event, out);
}
static void run_thunk_input_done(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_guest_input_done event; memcpy(&event, payload, sizeof event); run_on_input_done(view, head, &event, out);
}
static void run_thunk_monitor_down(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_guest_monitor_down event; memcpy(&event, payload, sizeof event); run_on_monitor_down(view, head, &event, out);
}
static void run_thunk_vm_event(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_guest_vm_event event; memcpy(&event, payload, sizeof event); run_on_vm_event(view, head, &event, out);
}
static void run_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event; memcpy(&event, payload, sizeof event); run_on_started(view, head, &event, out);
}
static void run_thunk_rb_wait_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_readback_wait_set event; memcpy(&event, payload, sizeof event); run_on_rb_wait_set(view, head, &event, out);
}
static void run_thunk_verify_timeout_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_verify_timeout_set event; memcpy(&event, payload, sizeof event); run_on_verify_timeout_set(view, head, &event, out);
}
static void run_thunk_stop_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_run_stop_wanted event; memcpy(&event, payload, sizeof event); run_on_stop_wanted(view, head, &event, out);
}

static void run_state_thunk_playbook(void *state, const ev_head *head, const unsigned char *payload) {
    work_playbook_loaded event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    run_state_on_playbook(state, head, &event, tail);
}
static void run_state_thunk_playbook_mods(void *state, const ev_head *head, const unsigned char *payload) {
    work_playbook_mods_set event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; run_state_on_playbook_mods(state, head, &event, tail);
}
static void run_state_thunk_run_started(void *state, const ev_head *head, const unsigned char *payload) {
    work_run_started event; memcpy(&event, payload, sizeof event); run_state_on_run_started(state, head, &event);
}
static void run_state_thunk_step_started(void *state, const ev_head *head, const unsigned char *payload) {
    work_step_started event; memcpy(&event, payload, sizeof event); run_state_on_step_started(state, head, &event);
}
static void run_state_thunk_step_ended(void *state, const ev_head *head, const unsigned char *payload) {
    work_step_ended event; memcpy(&event, payload, sizeof event); run_state_on_step_ended(state, head, &event);
}
static void run_state_thunk_verify_asked(void *state, const ev_head *head, const unsigned char *payload) {
    work_verify_asked event; memcpy(&event, payload, sizeof event); run_state_on_verify_asked(state, head, &event);
}
static void run_state_thunk_verify_answered(void *state, const ev_head *head, const unsigned char *payload) {
    work_verify_answered event; memcpy(&event, payload, sizeof event); run_state_on_verify_answered(state, head, &event);
}
static void run_state_thunk_verify_replied(void *state, const ev_head *head, const unsigned char *payload) {
    work_verify_replied event; memcpy(&event, payload, sizeof event); run_state_on_verify_replied(state, head, &event);
}
static void run_state_thunk_run_stop_detail(void *state, const ev_head *head, const unsigned char *payload) {
    work_run_stop_detail event; memcpy(&event, payload, sizeof event); run_state_on_run_stop_detail(state, head, &event);
}
static void run_state_thunk_gate_opened(void *state, const ev_head *head, const unsigned char *payload) {
    work_gate_opened event; memcpy(&event, payload, sizeof event); run_state_on_gate_opened(state, head, &event);
}
static void run_state_thunk_gate_refused(void *state, const ev_head *head, const unsigned char *payload) {
    work_gate_refused event; memcpy(&event, payload, sizeof event); run_state_on_gate_refused(state, head, &event);
}
static void run_state_thunk_run_ended(void *state, const ev_head *head, const unsigned char *payload) {
    work_run_ended event; memcpy(&event, payload, sizeof event); run_state_on_run_ended(state, head, &event);
}
static void run_state_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    work_tick event; memcpy(&event, payload, sizeof event); run_state_on_tick(state, head, &event);
}
static void run_state_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event; memcpy(&event, payload, sizeof event); run_state_on_clock_tick(state, head, &event);
}
static void run_state_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event; memcpy(&event, payload, sizeof event); run_state_on_clock_wake(state, head, &event);
}
static void run_state_thunk_screen_frame(void *state, const ev_head *head, const unsigned char *payload) {
    work_guest_screen_frame event; memcpy(&event, payload, sizeof event); run_state_on_screen_frame(state, head, &event);
}
static void run_state_thunk_console_locked(void *state, const ev_head *head, const unsigned char *payload) {
    work_guest_console_locked event; memcpy(&event, payload, sizeof event); run_state_on_console_locked(state, head, &event);
}
static void run_state_thunk_console_unlocked(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_unlocked event; memcpy(&event, payload, sizeof event); run_state_on_console_unlocked(state, head, &event);
}
static void run_state_thunk_input_done(void *state, const ev_head *head, const unsigned char *payload) {
    work_guest_input_done event; memcpy(&event, payload, sizeof event); run_state_on_input_done(state, head, &event);
}
static void run_state_thunk_monitor_down(void *state, const ev_head *head, const unsigned char *payload) {
    work_guest_monitor_down event; memcpy(&event, payload, sizeof event); run_state_on_monitor_down(state, head, &event);
}
static void run_state_thunk_monitor_up(void *state, const ev_head *head, const unsigned char *payload) {
    guest_monitor_up event; memcpy(&event, payload, sizeof event); run_state_on_monitor_up(state, head, &event);
}
static void run_state_thunk_rb_wait_set(void *state, const ev_head *head, const unsigned char *payload) {
    work_readback_wait_set event; memcpy(&event, payload, sizeof event); run_state_on_rb_wait_set(state, head, &event);
}
static void run_state_thunk_verify_timeout_set(void *state, const ev_head *head, const unsigned char *payload) {
    work_verify_timeout_set event; memcpy(&event, payload, sizeof event); run_state_on_verify_timeout_set(state, head, &event);
}
static void run_state_thunk_content_bound(void *state, const ev_head *head, const unsigned char *payload) {
    work_content_bound event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    run_state_on_content_bound(state, head, &event, tail);
}
static void run_state_thunk_content_failed(void *state, const ev_head *head, const unsigned char *payload) {
    work_content_failed event; memcpy(&event, payload, sizeof event); run_state_on_content_failed(state, head, &event);
}
static void run_state_thunk_media_dir_set(void *state, const ev_head *head, const unsigned char *payload) {
    work_media_dir_set event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    run_state_on_media_dir_set(state, head, &event, tail);
}
static void run_state_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event; memcpy(&event, payload, sizeof event); run_state_on_started(state, head, &event);
}

static void run_state_thunk_page_plan(void *state, const ev_head *head, const unsigned char *payload) {
    work_page_plan_loaded event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; run_state_on_page_plan(state, head, &event, tail);
}
static void run_state_thunk_page_started(void *state, const ev_head *head, const unsigned char *payload) {
    work_page_run_started event; memcpy(&event, payload, sizeof event); run_state_on_page_started(state, head, &event);
}
static void run_state_thunk_page_releases(void *state, const ev_head *head, const unsigned char *payload) {
    work_page_release_wanted event; memcpy(&event, payload, sizeof event); run_state_on_page_releases(state, head, &event);
}
static void run_state_thunk_page_moved(void *state, const ev_head *head, const unsigned char *payload) {
    work_page_moved event; memcpy(&event, payload, sizeof event); run_state_on_page_moved(state, head, &event);
}
static void run_state_thunk_site_cleared(void *state, const ev_head *head, const unsigned char *payload) {
    work_site_cleared event; memcpy(&event, payload, sizeof event); run_state_on_site_cleared(state, head, &event);
}

static const ev_entry *const run_slots[] = {
    &work_guest_click_wanted_entry,
    &work_guest_type_wanted_entry,
    &work_guest_key_wanted_entry,
    &work_guest_screen_wanted_entry,
    &work_guest_input_refused_entry,
    &work_guest_screen_frame_entry,
    &work_guest_screen_refused_entry,
    &work_guest_console_locked_entry,
    &guest_console_unlocked_entry,
    &work_guest_move_wanted_entry,
    &work_guest_input_done_entry,
    &work_guest_monitor_down_entry,
    &work_guest_vm_event_entry,
    &guest_monitor_up_entry,
    &clock_tick_entry,
    &clock_wake_entry,
    &work_guest_blob_type_wanted_entry,
};

static const ev_emit run_playbook_emits[] = {{.kind = WORK_REJECTED, .most = 1, .entry = &work_rejected_entry}};
static const ev_emit run_wanted_emits[] = {
    {.kind = WORK_REJECTED, .most = 1, .entry = &work_rejected_entry}, {.kind = WORK_RUN_STARTED, .most = 1, .entry = &work_run_started_entry},
    {.kind = WORK_STEP_STARTED, .most = 1, .entry = &work_step_started_entry}, {.kind = WORK_STEP_ENDED, .most = 1, .entry = &work_step_ended_entry},
    {.kind = WORK_RUN_ENDED, .most = 1, .entry = &work_run_ended_entry}, {.kind = RUN_SLOT_INPUT_MOVE, .most = 1, .entry = &work_guest_move_wanted_entry},
    {.kind = RUN_SLOT_INPUT_CLICK, .most = 1, .entry = &work_guest_click_wanted_entry},
    {.kind = RUN_SLOT_INPUT_TYPE, .most = 1, .entry = &work_guest_type_wanted_entry},
    {.kind = RUN_SLOT_INPUT_BLOB_TYPE, .most = 1, .entry = &work_guest_blob_type_wanted_entry},
    {.kind = RUN_SLOT_INPUT_KEY, .most = 1, .entry = &work_guest_key_wanted_entry},
    {.kind = RUN_SLOT_SCREEN_WANTED, .most = 1, .entry = &work_guest_screen_wanted_entry}, {.kind = RUN_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit run_tick_emits[] = {
    {.kind = WORK_STEP_ENDED, .most = 1, .entry = &work_step_ended_entry}, {.kind = WORK_RUN_ENDED, .most = 1, .entry = &work_run_ended_entry},
};
static const ev_emit run_clock_tick_emits[] = {
    {.kind = WORK_STEP_ENDED, .most = 1, .entry = &work_step_ended_entry}, {.kind = WORK_RUN_ENDED, .most = 1, .entry = &work_run_ended_entry},
    {.kind = RUN_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit run_input_done_emits[] = {
    {.kind = WORK_STEP_STARTED, .most = 1, .entry = &work_step_started_entry},
    {.kind = RUN_SLOT_SCREEN_WANTED, .most = 1, .entry = &work_guest_screen_wanted_entry}, {.kind = RUN_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit run_frame_emits[] = {
    {.kind = WORK_STEP_STARTED, .most = 1, .entry = &work_step_started_entry}, {.kind = WORK_TYPED_CONTENT, .most = 1, .entry = &work_typed_content_entry},
    {.kind = WORK_TYPED_FIELDS, .most = 1, .entry = &work_typed_fields_entry}, {.kind = WORK_VERIFY_ASKED, .most = 1, .entry = &work_verify_asked_entry},
    {.kind = RUN_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit run_preview_ended_emits[] = {
    {.kind = WORK_RUN_STOP_DETAIL, .most = 1, .entry = &work_run_stop_detail_entry},
    {.kind = WORK_STEP_STARTED, .most = 1, .entry = &work_step_started_entry}, {.kind = WORK_STEP_ENDED, .most = 1, .entry = &work_step_ended_entry},
    {.kind = WORK_RUN_ENDED, .most = 1, .entry = &work_run_ended_entry}, {.kind = RUN_SLOT_INPUT_MOVE, .most = 1, .entry = &work_guest_move_wanted_entry},
    {.kind = RUN_SLOT_INPUT_CLICK, .most = 1, .entry = &work_guest_click_wanted_entry},
    {.kind = RUN_SLOT_INPUT_TYPE, .most = 1, .entry = &work_guest_type_wanted_entry},
    {.kind = RUN_SLOT_INPUT_BLOB_TYPE, .most = 1, .entry = &work_guest_blob_type_wanted_entry},
    {.kind = RUN_SLOT_INPUT_KEY, .most = 1, .entry = &work_guest_key_wanted_entry},
    {.kind = RUN_SLOT_SCREEN_WANTED, .most = 1, .entry = &work_guest_screen_wanted_entry}, {.kind = RUN_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit run_readback_ended_emits[] = {{.kind = WORK_RUN_ENDED, .most = 1, .entry = &work_run_ended_entry}};
static const ev_emit run_verify_emits[] = {
    {.kind = WORK_REJECTED, .most = 1, .entry = &work_rejected_entry}, {.kind = WORK_STEP_STARTED, .most = 1, .entry = &work_step_started_entry},
    {.kind = WORK_STEP_ENDED, .most = 1, .entry = &work_step_ended_entry}, {.kind = WORK_RUN_ENDED, .most = 1, .entry = &work_run_ended_entry},
    {.kind = RUN_SLOT_INPUT_MOVE, .most = 1, .entry = &work_guest_move_wanted_entry},
    {.kind = RUN_SLOT_INPUT_CLICK, .most = 1, .entry = &work_guest_click_wanted_entry},
    {.kind = RUN_SLOT_INPUT_TYPE, .most = 1, .entry = &work_guest_type_wanted_entry},
    {.kind = RUN_SLOT_INPUT_BLOB_TYPE, .most = 1, .entry = &work_guest_blob_type_wanted_entry},
    {.kind = RUN_SLOT_INPUT_KEY, .most = 1, .entry = &work_guest_key_wanted_entry},
    {.kind = RUN_SLOT_SCREEN_WANTED, .most = 1, .entry = &work_guest_screen_wanted_entry}, {.kind = RUN_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit run_stop_emits[] = {
    {.kind = WORK_STEP_ENDED, .most = 1, .entry = &work_step_ended_entry}, {.kind = WORK_RUN_ENDED, .most = 1, .entry = &work_run_ended_entry},
};

static const ev_handler run_handlers[] = {
    {.kind = WORK_PLAYBOOK_LOADED, .least = sizeof(work_playbook_loaded), .entry = &work_playbook_loaded_entry,
     .handle = run_thunk_playbook, .emits = run_playbook_emits, .emit_count = 1},
    {.kind = WORK_PLAYBOOK_MODS_SET, .least = sizeof(work_playbook_mods_set), .entry = &work_playbook_mods_set_entry,
     .handle = run_thunk_playbook_mods, .emits = run_playbook_emits, .emit_count = 1},
    {.kind = WORK_SITE_START_ALLOWED, .least = sizeof(work_site_start_allowed), .entry = &work_site_start_allowed_entry,
     .handle = run_thunk_start_allowed, .emits = run_wanted_emits, .emit_count = 12},
    {.kind = WORK_TICK, .least = sizeof(work_tick), .entry = &work_tick_entry,
     .handle = run_thunk_tick, .emits = run_tick_emits, .emit_count = 2},
    {.kind = RUN_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = run_thunk_clock_tick, .emits = run_clock_tick_emits, .emit_count = 3},
    {.kind = RUN_SLOT_SCREEN_FRAME, .least = sizeof(work_guest_screen_frame), .entry = &work_guest_screen_frame_entry,
     .handle = run_thunk_screen_frame, .emits = run_frame_emits, .emit_count = 5},
    {.kind = WORK_VERIFY_ANSWERED, .least = sizeof(work_verify_answered), .entry = &work_verify_answered_entry,
     .handle = run_thunk_verify_answered, .emits = run_verify_emits, .emit_count = 11},
    {.kind = WORK_VERIFY_REPLIED, .least = sizeof(work_verify_replied), .entry = &work_verify_replied_entry,
     .handle = run_thunk_verify_replied, .emits = run_verify_emits, .emit_count = 11},
    {.kind = WORK_PREVIEW_ENDED, .least = sizeof(work_preview_ended), .entry = &work_preview_ended_entry,
     .handle = run_thunk_preview_ended, .emits = run_preview_ended_emits, .emit_count = 11},
    {.kind = WORK_READBACK_ENDED, .least = sizeof(work_readback_ended), .entry = &work_readback_ended_entry,
     .handle = run_thunk_readback_ended, .emits = run_readback_ended_emits, .emit_count = 1},
    {.kind = RUN_SLOT_CONSOLE_LOCKED, .least = sizeof(work_guest_console_locked), .entry = &work_guest_console_locked_entry,
     .handle = run_thunk_console_locked, .emits = run_stop_emits, .emit_count = 2},
    {.kind = RUN_SLOT_INPUT_REFUSED, .least = sizeof(work_guest_input_refused), .entry = &work_guest_input_refused_entry,
     .handle = run_thunk_input_refused, .emits = run_stop_emits, .emit_count = 2},
    {.kind = RUN_SLOT_SCREEN_REFUSED, .least = sizeof(work_guest_screen_refused), .entry = &work_guest_screen_refused_entry,
     .handle = run_thunk_screen_refused, .emits = run_stop_emits, .emit_count = 2},
    {.kind = RUN_SLOT_INPUT_DONE, .least = sizeof(work_guest_input_done), .entry = &work_guest_input_done_entry,
     .handle = run_thunk_input_done, .emits = run_input_done_emits, .emit_count = 3},
    {.kind = RUN_SLOT_MONITOR_DOWN, .least = sizeof(work_guest_monitor_down), .entry = &work_guest_monitor_down_entry,
     .handle = run_thunk_monitor_down, .emits = run_stop_emits, .emit_count = 2},
    {.kind = RUN_SLOT_VM_EVENT, .least = sizeof(work_guest_vm_event), .entry = &work_guest_vm_event_entry,
     .handle = run_thunk_vm_event, .emits = run_stop_emits, .emit_count = 2},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = run_thunk_started, .emits = run_stop_emits, .emit_count = 2},
    {.kind = WORK_READBACK_WAIT_SET, .least = sizeof(work_readback_wait_set), .entry = &work_readback_wait_set_entry,
     .handle = run_thunk_rb_wait_set, .emits = run_playbook_emits, .emit_count = 1},
    {.kind = WORK_VERIFY_TIMEOUT_SET, .least = sizeof(work_verify_timeout_set), .entry = &work_verify_timeout_set_entry,
     .handle = run_thunk_verify_timeout_set, .emits = run_playbook_emits, .emit_count = 1},
    {.kind = WORK_RUN_STOP_WANTED, .least = sizeof(work_run_stop_wanted), .entry = &work_run_stop_wanted_entry,
     .handle = run_thunk_stop_wanted, .emits = run_stop_emits, .emit_count = 2},
};

static const ev_fold run_state_folds[] = {
    {.kind = WORK_PLAYBOOK_LOADED, .least = sizeof(work_playbook_loaded), .entry = &work_playbook_loaded_entry, .fold = run_state_thunk_playbook},
    {.kind = WORK_PLAYBOOK_MODS_SET, .least = sizeof(work_playbook_mods_set), .entry = &work_playbook_mods_set_entry, .fold = run_state_thunk_playbook_mods},
    {.kind = WORK_RUN_STARTED, .least = sizeof(work_run_started), .entry = &work_run_started_entry, .fold = run_state_thunk_run_started},
    {.kind = WORK_STEP_STARTED, .least = sizeof(work_step_started), .entry = &work_step_started_entry, .fold = run_state_thunk_step_started},
    {.kind = WORK_STEP_ENDED, .least = sizeof(work_step_ended), .entry = &work_step_ended_entry, .fold = run_state_thunk_step_ended},
    {.kind = WORK_VERIFY_ASKED, .least = sizeof(work_verify_asked), .entry = &work_verify_asked_entry, .fold = run_state_thunk_verify_asked},
    {.kind = WORK_VERIFY_ANSWERED, .least = sizeof(work_verify_answered), .entry = &work_verify_answered_entry, .fold = run_state_thunk_verify_answered},
    {.kind = WORK_VERIFY_REPLIED, .least = sizeof(work_verify_replied), .entry = &work_verify_replied_entry, .fold = run_state_thunk_verify_replied},
    {.kind = WORK_RUN_STOP_DETAIL, .least = sizeof(work_run_stop_detail), .entry = &work_run_stop_detail_entry, .fold = run_state_thunk_run_stop_detail},
    {.kind = WORK_GATE_OPENED, .least = sizeof(work_gate_opened), .entry = &work_gate_opened_entry, .fold = run_state_thunk_gate_opened},
    {.kind = WORK_GATE_REFUSED, .least = sizeof(work_gate_refused), .entry = &work_gate_refused_entry, .fold = run_state_thunk_gate_refused},
    {.kind = WORK_RUN_ENDED, .least = sizeof(work_run_ended), .entry = &work_run_ended_entry, .fold = run_state_thunk_run_ended},
    {.kind = WORK_TICK, .least = sizeof(work_tick), .entry = &work_tick_entry, .fold = run_state_thunk_tick},
    {.kind = RUN_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = run_state_thunk_clock_tick},
    {.kind = RUN_SLOT_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = run_state_thunk_clock_wake},
    {.kind = RUN_SLOT_SCREEN_FRAME, .least = sizeof(work_guest_screen_frame), .entry = &work_guest_screen_frame_entry, .fold = run_state_thunk_screen_frame},
    {.kind = RUN_SLOT_CONSOLE_LOCKED, .least = sizeof(work_guest_console_locked), .entry = &work_guest_console_locked_entry,
     .fold = run_state_thunk_console_locked},
    {.kind = RUN_SLOT_CONSOLE_UNLOCKED, .least = sizeof(guest_console_unlocked), .entry = &guest_console_unlocked_entry,
     .fold = run_state_thunk_console_unlocked},
    {.kind = RUN_SLOT_INPUT_DONE, .least = sizeof(work_guest_input_done), .entry = &work_guest_input_done_entry, .fold = run_state_thunk_input_done},
    {.kind = RUN_SLOT_MONITOR_DOWN, .least = sizeof(work_guest_monitor_down), .entry = &work_guest_monitor_down_entry, .fold = run_state_thunk_monitor_down},
    {.kind = RUN_SLOT_MONITOR_UP, .least = sizeof(guest_monitor_up), .entry = &guest_monitor_up_entry, .fold = run_state_thunk_monitor_up},
    {.kind = WORK_READBACK_WAIT_SET, .least = sizeof(work_readback_wait_set), .entry = &work_readback_wait_set_entry, .fold = run_state_thunk_rb_wait_set},
    {.kind = WORK_VERIFY_TIMEOUT_SET, .least = sizeof(work_verify_timeout_set), .entry = &work_verify_timeout_set_entry,
     .fold = run_state_thunk_verify_timeout_set},
    {.kind = WORK_CONTENT_BOUND, .least = sizeof(work_content_bound), .entry = &work_content_bound_entry,
     .fold = run_state_thunk_content_bound},
    {.kind = WORK_CONTENT_FAILED, .least = sizeof(work_content_failed), .entry = &work_content_failed_entry,
     .fold = run_state_thunk_content_failed},
    {.kind = WORK_MEDIA_DIR_SET, .least = sizeof(work_media_dir_set), .entry = &work_media_dir_set_entry,
     .fold = run_state_thunk_media_dir_set},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = run_state_thunk_started},
    {.kind = WORK_PAGE_PLAN_LOADED, .least = sizeof(work_page_plan_loaded), .entry = &work_page_plan_loaded_entry,
     .fold = run_state_thunk_page_plan},
    {.kind = WORK_PAGE_RUN_STARTED, .least = sizeof(work_page_run_started), .entry = &work_page_run_started_entry,
     .fold = run_state_thunk_page_started},
    {.kind = WORK_PAGE_RELEASE_WANTED, .least = sizeof(work_page_release_wanted), .entry = &work_page_release_wanted_entry,
     .fold = run_state_thunk_page_releases},
    {.kind = WORK_PAGE_MOVED, .least = sizeof(work_page_moved), .entry = &work_page_moved_entry,
     .fold = run_state_thunk_page_moved},
    {.kind = WORK_SITE_CLEARED, .least = sizeof(work_site_cleared), .entry = &work_site_cleared_entry,
     .fold = run_state_thunk_site_cleared},
};

static const ev_selector run_selectors[] = {
    {.name = "work.run", .offset = 0, .bytes = sizeof(run_state),
     .folds = run_state_folds, .fold_count = sizeof run_state_folds / sizeof run_state_folds[0]},
};

static const ev_read run_reads[] = {
    {.selector = "work.run", .bytes = sizeof(run_state)},
};

const ev_module run_module = {
    .name = "work.run",
    .handlers = run_handlers,
    .handler_count = sizeof run_handlers / sizeof run_handlers[0],
    .reads = run_reads,
    .read_count = sizeof run_reads / sizeof run_reads[0],
    .selectors = run_selectors,
    .selector_count = sizeof run_selectors / sizeof run_selectors[0],
    .slots = run_slots,
    .slot_count = sizeof run_slots / sizeof run_slots[0],
    .state_bytes = sizeof(run_state),
};

const run_state *run_read_state(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_state));
}

bool run_emit_work_run_started(ev_out *out, const work_run_started *event) {
    unsigned char *payload = ev_reserve(out, WORK_RUN_STARTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool run_emit_work_step_started(ev_out *out, const work_step_started *event) {
    unsigned char *payload = ev_reserve(out, WORK_STEP_STARTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool run_emit_work_step_ended(ev_out *out, const work_step_ended *event) {
    unsigned char *payload = ev_reserve(out, WORK_STEP_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool run_emit_work_verify_asked(ev_out *out, const work_verify_asked *event) {
    unsigned char *payload = ev_reserve(out, WORK_VERIFY_ASKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool run_emit_work_typed_content(ev_out *out, const work_typed_content *event) {
    unsigned char *payload = ev_reserve(out, WORK_TYPED_CONTENT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
unsigned char *run_emit_work_typed_fields(ev_out *out, const work_typed_fields *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, WORK_TYPED_FIELDS, WORK_TYPED_FIELDS_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}
bool run_emit_work_run_stop_detail(ev_out *out, const work_run_stop_detail *event) {
    unsigned char *payload = ev_reserve(out, WORK_RUN_STOP_DETAIL, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool run_emit_work_run_ended(ev_out *out, const work_run_ended *event) {
    unsigned char *payload = ev_reserve(out, WORK_RUN_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool run_emit_work_rejected(ev_out *out, const work_rejected *event) {
    unsigned char *payload = ev_reserve(out, WORK_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool run_emit_guest_input_move_wanted(ev_out *out, const guest_input_move_wanted *event) {
    unsigned char *payload = ev_reserve(out, RUN_SLOT_INPUT_MOVE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool run_emit_guest_input_click_wanted(ev_out *out, const guest_input_click_wanted *event) {
    unsigned char *payload = ev_reserve(out, RUN_SLOT_INPUT_CLICK, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
unsigned char *run_emit_guest_input_type_wanted(ev_out *out, const work_guest_type_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_SLOT_INPUT_TYPE, GUEST_TYPE_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}
bool run_emit_guest_input_blob_type_wanted(ev_out *out, const work_guest_blob_type_wanted *event) {
    unsigned char *payload = ev_reserve(out, RUN_SLOT_INPUT_BLOB_TYPE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool run_emit_guest_input_key_wanted(ev_out *out, const guest_input_key_wanted *event) {
    unsigned char *payload = ev_reserve(out, RUN_SLOT_INPUT_KEY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool run_emit_guest_screen_wanted(ev_out *out, const guest_screen_wanted *event) {
    unsigned char *payload = ev_reserve(out, RUN_SLOT_SCREEN_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
