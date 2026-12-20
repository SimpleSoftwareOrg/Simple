#include <stddef.h>
#include <string.h>

#include "systems/desk/guest/screen/src/screen_glue.h"

static void screen_thunk_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    guest_screen_wanted event;
    memcpy(&event, payload, sizeof event);
    screen_on_wanted(view, head, &event, out);
}

static void screen_thunk_captured(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                  ev_out *out) {
    guest_screen_captured event;
    memcpy(&event, payload, sizeof event);
    screen_on_captured(view, head, &event, out);
}

static void screen_thunk_failed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    guest_screen_failed event;
    memcpy(&event, payload, sizeof event);
    screen_on_failed(view, head, &event, out);
}

static void screen_thunk_size_set(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                  ev_out *out) {
    guest_screen_size_set event;
    memcpy(&event, payload, sizeof event);
    screen_on_size_set(view, head, &event, out);
}

static void screen_state_thunk_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    guest_screen_wanted event;
    memcpy(&event, payload, sizeof event);
    screen_state_on_wanted(state, head, &event);
}

static void screen_state_thunk_captured(void *state, const ev_head *head, const unsigned char *payload) {
    guest_screen_captured event;
    memcpy(&event, payload, sizeof event);
    screen_state_on_captured(state, head, &event);
}

static void screen_state_thunk_failed(void *state, const ev_head *head, const unsigned char *payload) {
    guest_screen_failed event;
    memcpy(&event, payload, sizeof event);
    screen_state_on_failed(state, head, &event);
}

static void screen_state_thunk_frame(void *state, const ev_head *head, const unsigned char *payload) {
    guest_screen_frame event;
    memcpy(&event, payload, sizeof event);
    screen_state_on_frame(state, head, &event);
}

static void screen_state_thunk_size_set(void *state, const ev_head *head, const unsigned char *payload) {
    guest_screen_size_set event;
    memcpy(&event, payload, sizeof event);
    screen_state_on_size_set(state, head, &event);
}

static void screen_state_thunk_console_locked(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_locked event;
    memcpy(&event, payload, sizeof event);
    screen_state_on_console_locked(state, head, &event);
}

static void screen_state_thunk_console_unlocked(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_unlocked event;
    memcpy(&event, payload, sizeof event);
    screen_state_on_console_unlocked(state, head, &event);
}

static void screen_state_thunk_run_started(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_run_started event;
    memcpy(&event, payload, sizeof event);
    screen_state_on_run_started(state, head, &event);
}

static void screen_state_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    screen_state_on_started(state, head, &event);
}

static const ev_emit screen_wanted_emits[] = {
    {.kind = GUEST_SCREEN_REFUSED, .most = 1, .entry = &guest_screen_refused_entry},
    {.kind = GUEST_DRIVER_SCREEN_WANTED, .most = 1, .entry = &guest_driver_screen_wanted_entry},
};

static const ev_emit screen_captured_emits[] = {
    {.kind = GUEST_SCREEN_FRAME, .most = 1, .entry = &guest_screen_frame_entry},
    {.kind = GUEST_SCREEN_REFUSED, .most = 1, .entry = &guest_screen_refused_entry},
};

static const ev_emit screen_failed_emits[] = {
    {.kind = GUEST_SCREEN_REFUSED, .most = 1, .entry = &guest_screen_refused_entry},
};

static const ev_emit screen_size_set_emits[] = {
    {.kind = GUEST_SCREEN_REFUSED, .most = 1, .entry = &guest_screen_refused_entry},
};

static const ev_handler screen_handlers[] = {
    {.kind = GUEST_SCREEN_WANTED, .least = sizeof(guest_screen_wanted),
     .entry = &guest_screen_wanted_entry, .handle = screen_thunk_wanted,
     .emits = screen_wanted_emits, .emit_count = sizeof screen_wanted_emits / sizeof screen_wanted_emits[0]},
    {.kind = GUEST_SCREEN_CAPTURED, .least = sizeof(guest_screen_captured),
     .entry = &guest_screen_captured_entry, .handle = screen_thunk_captured,
     .emits = screen_captured_emits, .emit_count = sizeof screen_captured_emits / sizeof screen_captured_emits[0]},
    {.kind = GUEST_SCREEN_FAILED, .least = sizeof(guest_screen_failed),
     .entry = &guest_screen_failed_entry, .handle = screen_thunk_failed,
     .emits = screen_failed_emits, .emit_count = sizeof screen_failed_emits / sizeof screen_failed_emits[0]},
    {.kind = GUEST_SCREEN_SIZE_SET, .least = sizeof(guest_screen_size_set),
     .entry = &guest_screen_size_set_entry, .handle = screen_thunk_size_set,
     .emits = screen_size_set_emits, .emit_count = sizeof screen_size_set_emits / sizeof screen_size_set_emits[0]},
};

static const ev_fold screen_state_folds[] = {
    {.kind = GUEST_SCREEN_WANTED, .least = sizeof(guest_screen_wanted),
     .entry = &guest_screen_wanted_entry, .fold = screen_state_thunk_wanted},
    {.kind = GUEST_SCREEN_CAPTURED, .least = sizeof(guest_screen_captured),
     .entry = &guest_screen_captured_entry, .fold = screen_state_thunk_captured},
    {.kind = GUEST_SCREEN_FAILED, .least = sizeof(guest_screen_failed),
     .entry = &guest_screen_failed_entry, .fold = screen_state_thunk_failed},
    {.kind = GUEST_SCREEN_FRAME, .least = sizeof(guest_screen_frame),
     .entry = &guest_screen_frame_entry, .fold = screen_state_thunk_frame},
    {.kind = GUEST_SCREEN_SIZE_SET, .least = sizeof(guest_screen_size_set),
     .entry = &guest_screen_size_set_entry, .fold = screen_state_thunk_size_set},
    {.kind = GUEST_CONSOLE_LOCKED, .least = sizeof(guest_console_locked),
     .entry = &guest_console_locked_entry, .fold = screen_state_thunk_console_locked},
    {.kind = GUEST_CONSOLE_UNLOCKED, .least = sizeof(guest_console_unlocked),
     .entry = &guest_console_unlocked_entry, .fold = screen_state_thunk_console_unlocked},
    {.kind = GUEST_INPUT_RUN_STARTED, .least = sizeof(guest_input_run_started),
     .entry = &guest_input_run_started_entry, .fold = screen_state_thunk_run_started},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started),
     .entry = &ev_rt_started_entry, .fold = screen_state_thunk_started},
};

static const ev_selector screen_selectors[] = {
    {.name = "guest.screen", .offset = 0, .bytes = sizeof(screen_state),
     .folds = screen_state_folds, .fold_count = sizeof screen_state_folds / sizeof screen_state_folds[0]},
};

static const ev_read screen_reads[] = {
    {.selector = "guest.screen", .bytes = sizeof(screen_state)},
};

const ev_module screen_module = {
    .name = "guest.screen",
    .handlers = screen_handlers,
    .handler_count = sizeof screen_handlers / sizeof screen_handlers[0],
    .reads = screen_reads,
    .read_count = sizeof screen_reads / sizeof screen_reads[0],
    .selectors = screen_selectors,
    .selector_count = sizeof screen_selectors / sizeof screen_selectors[0],
    .state_bytes = sizeof(screen_state),
};

const screen_state *screen_read_state(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(screen_state));
}

bool screen_emit_frame(ev_out *out, const guest_screen_frame *event) {
    unsigned char *payload = ev_reserve(out, GUEST_SCREEN_FRAME, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool screen_emit_guest_screen_refused(ev_out *out, const guest_screen_refused *event) {
    unsigned char *payload = ev_reserve(out, GUEST_SCREEN_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool screen_emit_driver_wanted(ev_out *out, const guest_screen_wanted *event) {
    unsigned char *payload = ev_reserve(out, GUEST_DRIVER_SCREEN_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
