#include <stddef.h>
#include <string.h>

#include "systems/desk/work/verify/src/verify_glue.h"

static void verify_thunk_readback_loaded(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_readback_loaded event; memcpy(&event, payload, sizeof event); verify_on_readback_loaded(view, head, &event, out);
}
static void verify_thunk_preview_fields(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_preview_fields event; memcpy(&event, payload, sizeof event); verify_on_preview_fields(view, head, &event, out);
}
static void verify_thunk_verify_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_verify_answered event; memcpy(&event, payload, sizeof event); verify_on_verify_answered(view, head, &event, out);
}
static void verify_thunk_verify_replied(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_verify_replied event; memcpy(&event, payload, sizeof event); verify_on_verify_replied(view, head, &event, out);
}
static void verify_thunk_step_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_step_started event; memcpy(&event, payload, sizeof event); verify_on_step_started(view, head, &event, out);
}
static void verify_thunk_step_ended(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_step_ended event; memcpy(&event, payload, sizeof event); verify_on_step_ended(view, head, &event, out);
}
static void verify_thunk_run_ended(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_run_ended event; memcpy(&event, payload, sizeof event); verify_on_run_ended(view, head, &event, out);
}
static void verify_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_tick event; memcpy(&event, payload, sizeof event); verify_on_tick(view, head, &event, out);
}
static void verify_thunk_clock_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event; memcpy(&event, payload, sizeof event); verify_on_clock_tick(view, head, &event, out);
}
static void verify_thunk_screen_frame(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_guest_screen_frame event; memcpy(&event, payload, sizeof event); verify_on_screen_frame(view, head, &event, out);
}
static void verify_thunk_readback_address(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_readback_address event; memcpy(&event, payload, sizeof event); verify_on_readback_address(view, head, &event, out);
}
static void verify_thunk_console_locked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_guest_console_locked event; memcpy(&event, payload, sizeof event); verify_on_console_locked(view, head, &event, out);
}
static void verify_thunk_console_unlocked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    guest_console_unlocked event; memcpy(&event, payload, sizeof event); verify_on_console_unlocked(view, head, &event, out);
}
static void verify_thunk_verify_timeout_set(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    work_verify_timeout_set event; memcpy(&event, payload, sizeof event); verify_on_verify_timeout_set(view, head, &event, out);
}
static void verify_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event; memcpy(&event, payload, sizeof event); verify_on_started(view, head, &event, out);
}

static void verify_state_thunk_playbook(void *state, const ev_head *head, const unsigned char *payload) {
    work_playbook_loaded event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; verify_state_on_playbook(state, head, &event, tail);
}
static void verify_state_thunk_readback_loaded(void *state, const ev_head *head, const unsigned char *payload) {
    work_readback_loaded event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; verify_state_on_readback_loaded(state, head, &event, tail);
}
static void verify_state_thunk_run_started(void *state, const ev_head *head, const unsigned char *payload) {
    work_run_started event; memcpy(&event, payload, sizeof event); verify_state_on_run_started(state, head, &event);
}
static void verify_state_thunk_typed_content(void *state, const ev_head *head, const unsigned char *payload) {
    work_typed_content event; memcpy(&event, payload, sizeof event); verify_state_on_typed_content(state, head, &event);
}
static void verify_state_thunk_typed_fields(void *state, const ev_head *head, const unsigned char *payload) {
    work_typed_fields event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; verify_state_on_typed_fields(state, head, &event, tail);
}
static void verify_state_thunk_preview_fields(void *state, const ev_head *head, const unsigned char *payload) {
    work_preview_fields event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; verify_state_on_preview_fields(state, head, &event, tail);
}
static void verify_state_thunk_preview_asked(void *state, const ev_head *head, const unsigned char *payload) {
    work_preview_asked event; memcpy(&event, payload, sizeof event); verify_state_on_preview_asked(state, head, &event);
}
static void verify_state_thunk_preview_ended(void *state, const ev_head *head, const unsigned char *payload) {
    work_preview_ended event; memcpy(&event, payload, sizeof event); verify_state_on_preview_ended(state, head, &event);
}
static void verify_state_thunk_gate_opened(void *state, const ev_head *head, const unsigned char *payload) {
    work_gate_opened event; memcpy(&event, payload, sizeof event); verify_state_on_gate_opened(state, head, &event);
}
static void verify_state_thunk_gate_refused(void *state, const ev_head *head, const unsigned char *payload) {
    work_gate_refused event; memcpy(&event, payload, sizeof event); verify_state_on_gate_refused(state, head, &event);
}
static void verify_state_thunk_gate_result(void *state, const ev_head *head, const unsigned char *payload) {
    work_gate_result event; memcpy(&event, payload, sizeof event); verify_state_on_gate_result(state, head, &event);
}
static void verify_state_thunk_step_started(void *state, const ev_head *head, const unsigned char *payload) {
    work_step_started event; memcpy(&event, payload, sizeof event); verify_state_on_step_started(state, head, &event);
}
static void verify_state_thunk_step_ended(void *state, const ev_head *head, const unsigned char *payload) {
    work_step_ended event; memcpy(&event, payload, sizeof event); verify_state_on_step_ended(state, head, &event);
}
static void verify_state_thunk_run_ended(void *state, const ev_head *head, const unsigned char *payload) {
    work_run_ended event; memcpy(&event, payload, sizeof event); verify_state_on_run_ended(state, head, &event);
}
static void verify_state_thunk_verify_asked(void *state, const ev_head *head, const unsigned char *payload) {
    work_verify_asked event; memcpy(&event, payload, sizeof event); verify_state_on_verify_asked(state, head, &event);
}
static void verify_state_thunk_verify_answered(void *state, const ev_head *head, const unsigned char *payload) {
    work_verify_answered event; memcpy(&event, payload, sizeof event); verify_state_on_verify_answered(state, head, &event);
}
static void verify_state_thunk_verify_replied(void *state, const ev_head *head, const unsigned char *payload) {
    work_verify_replied event; memcpy(&event, payload, sizeof event); verify_state_on_verify_replied(state, head, &event);
}
static void verify_state_thunk_readback_started(void *state, const ev_head *head, const unsigned char *payload) {
    work_readback_started event; memcpy(&event, payload, sizeof event); verify_state_on_readback_started(state, head, &event);
}
static void verify_state_thunk_readback_address(void *state, const ev_head *head, const unsigned char *payload) {
    work_readback_address event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; verify_state_on_readback_address(state, head, &event, tail);
}
static void verify_state_thunk_readback_ended(void *state, const ev_head *head, const unsigned char *payload) {
    work_readback_ended event; memcpy(&event, payload, sizeof event); uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed}; verify_state_on_readback_ended(state, head, &event, tail);
}
static void verify_state_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    work_tick event; memcpy(&event, payload, sizeof event); verify_state_on_tick(state, head, &event);
}
static void verify_state_thunk_clock_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event; memcpy(&event, payload, sizeof event); verify_state_on_clock_tick(state, head, &event);
}
static void verify_state_thunk_clock_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event; memcpy(&event, payload, sizeof event); verify_state_on_clock_wake(state, head, &event);
}
static void verify_state_thunk_screen_frame(void *state, const ev_head *head, const unsigned char *payload) {
    work_guest_screen_frame event; memcpy(&event, payload, sizeof event); verify_state_on_screen_frame(state, head, &event);
}
static void verify_state_thunk_console_locked(void *state, const ev_head *head, const unsigned char *payload) {
    work_guest_console_locked event; memcpy(&event, payload, sizeof event); verify_state_on_console_locked(state, head, &event);
}
static void verify_state_thunk_console_unlocked(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_unlocked event; memcpy(&event, payload, sizeof event); verify_state_on_console_unlocked(state, head, &event);
}
static void verify_state_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event; memcpy(&event, payload, sizeof event); verify_state_on_started(state, head, &event);
}
static void verify_state_thunk_verify_timeout_set(void *state, const ev_head *head, const unsigned char *payload) {
    work_verify_timeout_set event; memcpy(&event, payload, sizeof event); verify_state_on_verify_timeout_set(state, head, &event);
}
static void verify_state_thunk_rb_wait_set(void *state, const ev_head *head, const unsigned char *payload) {
    work_readback_wait_set event; memcpy(&event, payload, sizeof event); verify_state_on_rb_wait_set(state, head, &event);
}

static const ev_entry *const verify_slots[] = {
    &work_guest_click_wanted_entry, &work_guest_type_wanted_entry, &work_guest_key_wanted_entry,
    &work_guest_screen_wanted_entry, &work_guest_screen_frame_entry, &work_guest_console_locked_entry,
    &guest_console_unlocked_entry, &work_guest_move_wanted_entry, &clock_tick_entry, &clock_wake_entry,
};

static const ev_emit verify_reject_emits[] = {
    {.kind = WORK_REJECTED, .most = 1, .entry = &work_rejected_entry},
};
static const ev_emit verify_wake_emits[] = {
    {.kind = VERIFY_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit verify_pv_fields_emits[] = {
    {.kind = WORK_REJECTED, .most = 1, .entry = &work_rejected_entry},
    {.kind = WORK_PREVIEW_ASKED, .most = 1, .entry = &work_preview_asked_entry},
    {.kind = WORK_PREVIEW_ENDED, .most = 1, .entry = &work_preview_ended_entry},
    {.kind = WORK_GATE_OPENED, .most = 1, .entry = &work_gate_opened_entry},
    {.kind = WORK_GATE_REFUSED, .most = 1, .entry = &work_gate_refused_entry},
    {.kind = WORK_GATE_RESULT, .most = 1, .entry = &work_gate_result_entry},
    {.kind = VERIFY_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit verify_answered_emits[] = {
    {.kind = WORK_REJECTED, .most = 1, .entry = &work_rejected_entry},
    {.kind = WORK_PREVIEW_ASKED, .most = 1, .entry = &work_preview_asked_entry},
    {.kind = WORK_PREVIEW_ENDED, .most = 1, .entry = &work_preview_ended_entry},
    {.kind = WORK_GATE_OPENED, .most = 1, .entry = &work_gate_opened_entry},
    {.kind = WORK_GATE_REFUSED, .most = 1, .entry = &work_gate_refused_entry},
    {.kind = WORK_GATE_RESULT, .most = 1, .entry = &work_gate_result_entry},
    {.kind = WORK_READBACK_ENDED, .most = 1, .entry = &work_readback_ended_entry},
    {.kind = VERIFY_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit verify_gate_emits[] = {
    {.kind = WORK_GATE_OPENED, .most = 1, .entry = &work_gate_opened_entry},
    {.kind = WORK_GATE_REFUSED, .most = 1, .entry = &work_gate_refused_entry},
    {.kind = WORK_GATE_RESULT, .most = 1, .entry = &work_gate_result_entry},
    {.kind = WORK_READBACK_ENDED, .most = 1, .entry = &work_readback_ended_entry},
};
static const ev_emit verify_run_ended_emits[] = {
    {.kind = WORK_GATE_REFUSED, .most = 1, .entry = &work_gate_refused_entry},
    {.kind = WORK_GATE_RESULT, .most = 1, .entry = &work_gate_result_entry},
    {.kind = WORK_READBACK_STARTED, .most = 1, .entry = &work_readback_started_entry},
    {.kind = VERIFY_SLOT_INPUT_MOVE, .most = 1, .entry = &work_guest_move_wanted_entry},
    {.kind = VERIFY_SLOT_INPUT_CLICK, .most = 1, .entry = &work_guest_click_wanted_entry},
    {.kind = VERIFY_SLOT_INPUT_TYPE, .most = 1, .entry = &work_guest_type_wanted_entry},
    {.kind = VERIFY_SLOT_INPUT_KEY, .most = 1, .entry = &work_guest_key_wanted_entry},
    {.kind = VERIFY_SLOT_SCREEN_WANTED, .most = 1, .entry = &work_guest_screen_wanted_entry},
    {.kind = VERIFY_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit verify_step_ended_emits[] = {
    {.kind = WORK_GATE_OPENED, .most = 1, .entry = &work_gate_opened_entry},
    {.kind = WORK_GATE_REFUSED, .most = 1, .entry = &work_gate_refused_entry},
    {.kind = WORK_GATE_RESULT, .most = 1, .entry = &work_gate_result_entry},
    {.kind = WORK_READBACK_STARTED, .most = 1, .entry = &work_readback_started_entry},
    {.kind = VERIFY_SLOT_INPUT_MOVE, .most = 1, .entry = &work_guest_move_wanted_entry},
    {.kind = VERIFY_SLOT_INPUT_CLICK, .most = 1, .entry = &work_guest_click_wanted_entry},
    {.kind = VERIFY_SLOT_INPUT_TYPE, .most = 1, .entry = &work_guest_type_wanted_entry},
    {.kind = VERIFY_SLOT_INPUT_KEY, .most = 1, .entry = &work_guest_key_wanted_entry},
    {.kind = VERIFY_SLOT_SCREEN_WANTED, .most = 1, .entry = &work_guest_screen_wanted_entry},
    {.kind = VERIFY_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit verify_rb_start_emits[] = {
    {.kind = WORK_GATE_OPENED, .most = 1, .entry = &work_gate_opened_entry},
    {.kind = WORK_GATE_REFUSED, .most = 1, .entry = &work_gate_refused_entry},
    {.kind = WORK_GATE_RESULT, .most = 1, .entry = &work_gate_result_entry},
    {.kind = WORK_READBACK_STARTED, .most = 1, .entry = &work_readback_started_entry},
    {.kind = WORK_READBACK_ENDED, .most = 1, .entry = &work_readback_ended_entry},
    {.kind = VERIFY_SLOT_INPUT_MOVE, .most = 1, .entry = &work_guest_move_wanted_entry},
    {.kind = VERIFY_SLOT_INPUT_CLICK, .most = 1, .entry = &work_guest_click_wanted_entry},
    {.kind = VERIFY_SLOT_INPUT_TYPE, .most = 1, .entry = &work_guest_type_wanted_entry},
    {.kind = VERIFY_SLOT_INPUT_KEY, .most = 1, .entry = &work_guest_key_wanted_entry},
    {.kind = VERIFY_SLOT_SCREEN_WANTED, .most = 1, .entry = &work_guest_screen_wanted_entry},
    {.kind = VERIFY_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};
static const ev_emit verify_rb_step_emits[] = {
    {.kind = WORK_PREVIEW_ENDED, .most = 1, .entry = &work_preview_ended_entry},
    {.kind = WORK_GATE_OPENED, .most = 1, .entry = &work_gate_opened_entry},
    {.kind = WORK_GATE_REFUSED, .most = 1, .entry = &work_gate_refused_entry},
    {.kind = WORK_GATE_RESULT, .most = 1, .entry = &work_gate_result_entry},
    {.kind = WORK_READBACK_STARTED, .most = 1, .entry = &work_readback_started_entry},
    {.kind = WORK_READBACK_ENDED, .most = 1, .entry = &work_readback_ended_entry},
    {.kind = WORK_VERIFY_ASKED, .most = 1, .entry = &work_verify_asked_entry},
    {.kind = VERIFY_SLOT_INPUT_MOVE, .most = 1, .entry = &work_guest_move_wanted_entry},
    {.kind = VERIFY_SLOT_INPUT_CLICK, .most = 1, .entry = &work_guest_click_wanted_entry},
    {.kind = VERIFY_SLOT_INPUT_TYPE, .most = 1, .entry = &work_guest_type_wanted_entry},
    {.kind = VERIFY_SLOT_INPUT_KEY, .most = 1, .entry = &work_guest_key_wanted_entry},
    {.kind = VERIFY_SLOT_SCREEN_WANTED, .most = 1, .entry = &work_guest_screen_wanted_entry},
    {.kind = VERIFY_SLOT_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler verify_handlers[] = {
    {.kind = WORK_READBACK_LOADED, .least = sizeof(work_readback_loaded), .entry = &work_readback_loaded_entry,
     .handle = verify_thunk_readback_loaded, .emits = verify_reject_emits, .emit_count = 1},
    {.kind = WORK_PREVIEW_FIELDS, .least = sizeof(work_preview_fields), .entry = &work_preview_fields_entry,
     .handle = verify_thunk_preview_fields, .emits = verify_pv_fields_emits, .emit_count = 7},
    {.kind = WORK_VERIFY_ANSWERED, .least = sizeof(work_verify_answered), .entry = &work_verify_answered_entry,
     .handle = verify_thunk_verify_answered, .emits = verify_answered_emits, .emit_count = 8},
    {.kind = WORK_VERIFY_REPLIED, .least = sizeof(work_verify_replied), .entry = &work_verify_replied_entry,
     .handle = verify_thunk_verify_replied, .emits = verify_answered_emits, .emit_count = 8},
    {.kind = WORK_STEP_STARTED, .least = sizeof(work_step_started), .entry = &work_step_started_entry,
     .handle = verify_thunk_step_started, .emits = verify_gate_emits, .emit_count = 4},
    {.kind = WORK_STEP_ENDED, .least = sizeof(work_step_ended), .entry = &work_step_ended_entry,
     .handle = verify_thunk_step_ended, .emits = verify_step_ended_emits, .emit_count = 10},
    {.kind = WORK_RUN_ENDED, .least = sizeof(work_run_ended), .entry = &work_run_ended_entry,
     .handle = verify_thunk_run_ended, .emits = verify_run_ended_emits, .emit_count = 9},
    {.kind = WORK_TICK, .least = sizeof(work_tick), .entry = &work_tick_entry,
     .handle = verify_thunk_tick, .emits = verify_rb_step_emits, .emit_count = 13},
    {.kind = VERIFY_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = verify_thunk_clock_tick, .emits = verify_rb_step_emits, .emit_count = 13},
    {.kind = VERIFY_SLOT_SCREEN_FRAME, .least = sizeof(work_guest_screen_frame), .entry = &work_guest_screen_frame_entry,
     .handle = verify_thunk_screen_frame, .emits = verify_rb_step_emits, .emit_count = 13},
    {.kind = WORK_READBACK_ADDRESS, .least = sizeof(work_readback_address), .entry = &work_readback_address_entry,
     .handle = verify_thunk_readback_address, .emits = verify_reject_emits, .emit_count = 1},
    {.kind = VERIFY_SLOT_CONSOLE_LOCKED, .least = sizeof(work_guest_console_locked), .entry = &work_guest_console_locked_entry,
     .handle = verify_thunk_console_locked, .emits = verify_gate_emits, .emit_count = 4},
    {.kind = VERIFY_SLOT_CONSOLE_UNLOCKED, .least = sizeof(guest_console_unlocked), .entry = &guest_console_unlocked_entry,
     .handle = verify_thunk_console_unlocked, .emits = verify_wake_emits, .emit_count = 1},
    {.kind = WORK_VERIFY_TIMEOUT_SET, .least = sizeof(work_verify_timeout_set), .entry = &work_verify_timeout_set_entry,
     .handle = verify_thunk_verify_timeout_set, .emits = verify_reject_emits, .emit_count = 1},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = verify_thunk_started, .emits = verify_rb_start_emits, .emit_count = 11},
};

static const ev_fold verify_state_folds[] = {
    {.kind = WORK_PLAYBOOK_LOADED, .least = sizeof(work_playbook_loaded), .entry = &work_playbook_loaded_entry, .fold = verify_state_thunk_playbook},
    {.kind = WORK_READBACK_LOADED, .least = sizeof(work_readback_loaded), .entry = &work_readback_loaded_entry, .fold = verify_state_thunk_readback_loaded},
    {.kind = WORK_RUN_STARTED, .least = sizeof(work_run_started), .entry = &work_run_started_entry, .fold = verify_state_thunk_run_started},
    {.kind = WORK_TYPED_CONTENT, .least = sizeof(work_typed_content), .entry = &work_typed_content_entry, .fold = verify_state_thunk_typed_content},
    {.kind = WORK_TYPED_FIELDS, .least = sizeof(work_typed_fields), .entry = &work_typed_fields_entry, .fold = verify_state_thunk_typed_fields},
    {.kind = WORK_PREVIEW_FIELDS, .least = sizeof(work_preview_fields), .entry = &work_preview_fields_entry, .fold = verify_state_thunk_preview_fields},
    {.kind = WORK_PREVIEW_ASKED, .least = sizeof(work_preview_asked), .entry = &work_preview_asked_entry, .fold = verify_state_thunk_preview_asked},
    {.kind = WORK_PREVIEW_ENDED, .least = sizeof(work_preview_ended), .entry = &work_preview_ended_entry, .fold = verify_state_thunk_preview_ended},
    {.kind = WORK_GATE_OPENED, .least = sizeof(work_gate_opened), .entry = &work_gate_opened_entry, .fold = verify_state_thunk_gate_opened},
    {.kind = WORK_GATE_REFUSED, .least = sizeof(work_gate_refused), .entry = &work_gate_refused_entry, .fold = verify_state_thunk_gate_refused},
    {.kind = WORK_GATE_RESULT, .least = sizeof(work_gate_result), .entry = &work_gate_result_entry, .fold = verify_state_thunk_gate_result},
    {.kind = WORK_STEP_STARTED, .least = sizeof(work_step_started), .entry = &work_step_started_entry, .fold = verify_state_thunk_step_started},
    {.kind = WORK_STEP_ENDED, .least = sizeof(work_step_ended), .entry = &work_step_ended_entry, .fold = verify_state_thunk_step_ended},
    {.kind = WORK_RUN_ENDED, .least = sizeof(work_run_ended), .entry = &work_run_ended_entry, .fold = verify_state_thunk_run_ended},
    {.kind = WORK_VERIFY_ASKED, .least = sizeof(work_verify_asked), .entry = &work_verify_asked_entry, .fold = verify_state_thunk_verify_asked},
    {.kind = WORK_VERIFY_ANSWERED, .least = sizeof(work_verify_answered), .entry = &work_verify_answered_entry, .fold = verify_state_thunk_verify_answered},
    {.kind = WORK_VERIFY_REPLIED, .least = sizeof(work_verify_replied), .entry = &work_verify_replied_entry, .fold = verify_state_thunk_verify_replied},
    {.kind = WORK_READBACK_STARTED, .least = sizeof(work_readback_started), .entry = &work_readback_started_entry, .fold = verify_state_thunk_readback_started},
    {.kind = WORK_READBACK_ADDRESS, .least = sizeof(work_readback_address), .entry = &work_readback_address_entry,
     .fold = verify_state_thunk_readback_address},
    {.kind = WORK_READBACK_ENDED, .least = sizeof(work_readback_ended), .entry = &work_readback_ended_entry, .fold = verify_state_thunk_readback_ended},
    {.kind = WORK_TICK, .least = sizeof(work_tick), .entry = &work_tick_entry, .fold = verify_state_thunk_tick},
    {.kind = VERIFY_SLOT_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = verify_state_thunk_clock_tick},
    {.kind = VERIFY_SLOT_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = verify_state_thunk_clock_wake},
    {.kind = VERIFY_SLOT_SCREEN_FRAME, .least = sizeof(work_guest_screen_frame), .entry = &work_guest_screen_frame_entry,
     .fold = verify_state_thunk_screen_frame},
    {.kind = VERIFY_SLOT_CONSOLE_LOCKED, .least = sizeof(work_guest_console_locked), .entry = &work_guest_console_locked_entry,
     .fold = verify_state_thunk_console_locked},
    {.kind = VERIFY_SLOT_CONSOLE_UNLOCKED, .least = sizeof(guest_console_unlocked), .entry = &guest_console_unlocked_entry,
     .fold = verify_state_thunk_console_unlocked},
    {.kind = WORK_VERIFY_TIMEOUT_SET, .least = sizeof(work_verify_timeout_set), .entry = &work_verify_timeout_set_entry,
     .fold = verify_state_thunk_verify_timeout_set},
    {.kind = WORK_READBACK_WAIT_SET, .least = sizeof(work_readback_wait_set), .entry = &work_readback_wait_set_entry, .fold = verify_state_thunk_rb_wait_set},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = verify_state_thunk_started},
};

static const ev_selector verify_selectors[] = {
    {.name = "work.verify", .offset = 0, .bytes = sizeof(verify_state),
     .folds = verify_state_folds, .fold_count = sizeof verify_state_folds / sizeof verify_state_folds[0]},
};
static const ev_read verify_reads[] = {
    {.selector = "work.verify", .bytes = sizeof(verify_state)},
};
const ev_module verify_module = {
    .name = "work.verify", .handlers = verify_handlers,
    .handler_count = sizeof verify_handlers / sizeof verify_handlers[0],
    .reads = verify_reads, .read_count = sizeof verify_reads / sizeof verify_reads[0],
    .selectors = verify_selectors, .selector_count = sizeof verify_selectors / sizeof verify_selectors[0],
    .slots = verify_slots, .slot_count = sizeof verify_slots / sizeof verify_slots[0],
    .state_bytes = sizeof(verify_state),
};

const verify_state *verify_read_state(const ev_view *view) { return ev_view_state(view, 0, sizeof(verify_state)); }

bool verify_emit_preview_asked(ev_out *out, const work_preview_asked *event) {
    unsigned char *payload = ev_reserve(out, WORK_PREVIEW_ASKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool verify_emit_preview_ended(ev_out *out, const work_preview_ended *event) {
    unsigned char *payload = ev_reserve(out, WORK_PREVIEW_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool verify_emit_verify_asked(ev_out *out, const work_verify_asked *event) {
    unsigned char *payload = ev_reserve(out, WORK_VERIFY_ASKED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool verify_emit_gate_opened(ev_out *out, const work_gate_opened *event) {
    unsigned char *payload = ev_reserve(out, WORK_GATE_OPENED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool verify_emit_gate_refused(ev_out *out, const work_gate_refused *event) {
    unsigned char *payload = ev_reserve(out, WORK_GATE_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool verify_emit_gate_result(ev_out *out, const work_gate_result *event) {
    unsigned char *payload = ev_reserve(out, WORK_GATE_RESULT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool verify_emit_readback_started(ev_out *out, const work_readback_started *event) {
    unsigned char *payload = ev_reserve(out, WORK_READBACK_STARTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
unsigned char *verify_emit_readback_ended(ev_out *out, const work_readback_ended *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, WORK_READBACK_ENDED, WORK_READBACK_ENDED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}
bool verify_emit_rejected(ev_out *out, const work_rejected *event) {
    unsigned char *payload = ev_reserve(out, WORK_REJECTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool verify_emit_move(ev_out *out, const guest_input_move_wanted *event) {
    unsigned char *payload = ev_reserve(out, VERIFY_SLOT_INPUT_MOVE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool verify_emit_click(ev_out *out, const guest_input_click_wanted *event) {
    unsigned char *payload = ev_reserve(out, VERIFY_SLOT_INPUT_CLICK, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
unsigned char *verify_emit_type(ev_out *out, const guest_input_type_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, VERIFY_SLOT_INPUT_TYPE, GUEST_TYPE_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event); return payload + sizeof *event;
}
bool verify_emit_key(ev_out *out, const guest_input_key_wanted *event) {
    unsigned char *payload = ev_reserve(out, VERIFY_SLOT_INPUT_KEY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
bool verify_emit_screen_wanted(ev_out *out, const guest_screen_wanted *event) {
    unsigned char *payload = ev_reserve(out, VERIFY_SLOT_SCREEN_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event); ev_commit(out); return true;
}
