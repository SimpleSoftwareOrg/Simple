#include <stddef.h>
#include <string.h>

#include "systems/desk/guest/guest_gate/src/guest_gate_internal.h"

static void guest_gate_thunk_pointer_move(const ev_view *view, const ev_head *head,
                                          const unsigned char *payload, ev_out *out) {
    guest_input_pointer_move event;
    memcpy(&event, payload, sizeof event);
    guest_gate_on_pointer_move(view, head, &event, out);
}

static void guest_gate_thunk_button(const ev_view *view, const ev_head *head,
                                    const unsigned char *payload, ev_out *out) {
    guest_input_button event;
    memcpy(&event, payload, sizeof event);
    guest_gate_on_button(view, head, &event, out);
}

static void guest_gate_thunk_key(const ev_view *view, const ev_head *head,
                                 const unsigned char *payload, ev_out *out) {
    guest_input_key event;
    memcpy(&event, payload, sizeof event);
    guest_gate_on_key(view, head, &event, out);
}

static void guest_gate_thunk_blob_key(const ev_view *view, const ev_head *head,
                                      const unsigned char *payload, ev_out *out) {
    guest_input_blob_key event;
    memcpy(&event, payload, sizeof event);
    guest_gate_on_blob_key(view, head, &event, out);
}

static void guest_gate_state_thunk_locked(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_locked event;
    memcpy(&event, payload, sizeof event);
    guest_gate_state_on_locked(state, head, &event);
}

static void guest_gate_state_thunk_unlocked(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_unlocked event;
    memcpy(&event, payload, sizeof event);
    guest_gate_state_on_unlocked(state, head, &event);
}

static void guest_gate_state_thunk_driver_key(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_key event;
    memcpy(&event, payload, sizeof event);
    guest_gate_state_on_driver_key(state, head, &event);
}

static void guest_gate_state_thunk_input_failed(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_failed event;
    memcpy(&event, payload, sizeof event);
    guest_gate_state_on_input_failed(state, head, &event);
}

static void guest_gate_state_thunk_run_started(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_run_started event;
    memcpy(&event, payload, sizeof event);
    guest_gate_state_on_run_started(state, head, &event);
}

static void guest_gate_state_thunk_key_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_key_wanted event;
    memcpy(&event, payload, sizeof event);
    guest_gate_state_on_key_wanted(state, head, &event);
}

static void guest_gate_state_thunk_input_refused(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_refused event;
    memcpy(&event, payload, sizeof event);
    guest_gate_state_on_input_refused(state, head, &event);
}

static const ev_emit guest_gate_move_emits[] = {
    {.kind = GUEST_DRIVER_POINTER_MOVE, .most = 1, .entry = &guest_driver_pointer_move_entry},
    {.kind = GUEST_INPUT_FAILED, .most = 1, .entry = &guest_input_failed_entry},
};

static const ev_emit guest_gate_button_emits[] = {
    {.kind = GUEST_DRIVER_BUTTON, .most = 1, .entry = &guest_driver_button_entry},
    {.kind = GUEST_INPUT_FAILED, .most = 1, .entry = &guest_input_failed_entry},
};

static const ev_emit guest_gate_key_emits[] = {
    {.kind = GUEST_DRIVER_KEY, .most = 1, .entry = &guest_driver_key_entry},
    {.kind = GUEST_INPUT_FAILED, .most = 1, .entry = &guest_input_failed_entry},
};

static const ev_emit guest_gate_blob_key_emits[] = {
    {.kind = GUEST_DRIVER_BLOB_KEY, .most = 1, .entry = &guest_driver_blob_key_entry},
    {.kind = GUEST_INPUT_FAILED, .most = 1, .entry = &guest_input_failed_entry},
};

static const ev_handler guest_gate_handlers[] = {
    {.kind = GUEST_INPUT_POINTER_MOVE, .least = sizeof(guest_input_pointer_move),
     .entry = &guest_input_pointer_move_entry, .handle = guest_gate_thunk_pointer_move,
     .emits = guest_gate_move_emits, .emit_count = sizeof guest_gate_move_emits / sizeof guest_gate_move_emits[0]},
    {.kind = GUEST_INPUT_BUTTON, .least = sizeof(guest_input_button),
     .entry = &guest_input_button_entry, .handle = guest_gate_thunk_button,
     .emits = guest_gate_button_emits,
     .emit_count = sizeof guest_gate_button_emits / sizeof guest_gate_button_emits[0]},
    {.kind = GUEST_INPUT_KEY, .least = sizeof(guest_input_key),
     .entry = &guest_input_key_entry, .handle = guest_gate_thunk_key,
     .emits = guest_gate_key_emits, .emit_count = sizeof guest_gate_key_emits / sizeof guest_gate_key_emits[0]},
    {.kind = GUEST_INPUT_BLOB_KEY, .least = sizeof(guest_input_blob_key),
     .entry = &guest_input_blob_key_entry, .handle = guest_gate_thunk_blob_key,
     .emits = guest_gate_blob_key_emits,
     .emit_count = sizeof guest_gate_blob_key_emits / sizeof guest_gate_blob_key_emits[0]},
};

static const ev_fold guest_gate_state_folds[] = {
    {.kind = GUEST_CONSOLE_LOCKED, .least = sizeof(guest_console_locked),
     .entry = &guest_console_locked_entry, .fold = guest_gate_state_thunk_locked},
    {.kind = GUEST_CONSOLE_UNLOCKED, .least = sizeof(guest_console_unlocked),
     .entry = &guest_console_unlocked_entry, .fold = guest_gate_state_thunk_unlocked},
    {.kind = GUEST_DRIVER_KEY, .least = sizeof(guest_input_key),
     .entry = &guest_driver_key_entry, .fold = guest_gate_state_thunk_driver_key},
    {.kind = GUEST_INPUT_FAILED, .least = sizeof(guest_input_failed),
     .entry = &guest_input_failed_entry, .fold = guest_gate_state_thunk_input_failed},
    {.kind = GUEST_INPUT_RUN_STARTED, .least = sizeof(guest_input_run_started),
     .entry = &guest_input_run_started_entry, .fold = guest_gate_state_thunk_run_started},
    {.kind = GUEST_INPUT_KEY_WANTED, .least = sizeof(guest_input_key_wanted),
     .entry = &guest_input_key_wanted_entry, .fold = guest_gate_state_thunk_key_wanted},
    {.kind = GUEST_INPUT_REFUSED, .least = sizeof(guest_input_refused),
     .entry = &guest_input_refused_entry, .fold = guest_gate_state_thunk_input_refused},
};

static const ev_selector guest_gate_selectors[] = {
    {.name = "guest.guest_gate", .offset = 0, .bytes = sizeof(guest_gate_state),
     .folds = guest_gate_state_folds,
     .fold_count = sizeof guest_gate_state_folds / sizeof guest_gate_state_folds[0]},
};

static const ev_read guest_gate_reads[] = {
    {.selector = "guest.guest_gate", .bytes = sizeof(guest_gate_state)},
};

const ev_module guest_gate_module = {
    .name = "guest.guest_gate",
    .handlers = guest_gate_handlers,
    .handler_count = sizeof guest_gate_handlers / sizeof guest_gate_handlers[0],
    .reads = guest_gate_reads,
    .read_count = sizeof guest_gate_reads / sizeof guest_gate_reads[0],
    .selectors = guest_gate_selectors,
    .selector_count = sizeof guest_gate_selectors / sizeof guest_gate_selectors[0],
    .state_bytes = sizeof(guest_gate_state),
};

const guest_gate_state *guest_gate_read_state(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(guest_gate_state));
}

bool guest_gate_emit_driver_move(ev_out *out, const guest_input_pointer_move *event) {
    unsigned char *payload = ev_reserve(out, GUEST_DRIVER_POINTER_MOVE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool guest_gate_emit_driver_button(ev_out *out, const guest_input_button *event) {
    unsigned char *payload = ev_reserve(out, GUEST_DRIVER_BUTTON, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool guest_gate_emit_driver_key(ev_out *out, const guest_input_key *event) {
    unsigned char *payload = ev_reserve(out, GUEST_DRIVER_KEY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool guest_gate_emit_driver_blob_key(ev_out *out, const guest_input_blob_key *event) {
    unsigned char *payload = ev_reserve(out, GUEST_DRIVER_BLOB_KEY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool guest_gate_emit_input_failed(ev_out *out, const guest_input_failed *event) {
    unsigned char *payload = ev_reserve(out, GUEST_INPUT_FAILED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
