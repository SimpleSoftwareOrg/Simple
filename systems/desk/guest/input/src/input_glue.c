#include <stddef.h>
#include <string.h>

#include "systems/desk/guest/input/src/input_glue.h"

static void input_thunk_move_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    guest_input_move_wanted event;
    memcpy(&event, payload, sizeof event);
    input_on_move_wanted(view, head, &event, out);
}

static void input_thunk_click_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    guest_input_click_wanted event;
    memcpy(&event, payload, sizeof event);
    input_on_click_wanted(view, head, &event, out);
}

static void input_thunk_type_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    guest_input_type_wanted event;
    memcpy(&event, payload, sizeof event);
    input_on_type_wanted(view, head, &event, out);
}

static void input_thunk_blob_type_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                         ev_out *out) {
    guest_input_blob_type_wanted event;
    memcpy(&event, payload, sizeof event);
    input_on_blob_type_wanted(view, head, &event, out);
}

static void input_thunk_key_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                   ev_out *out) {
    guest_input_key_wanted event;
    memcpy(&event, payload, sizeof event);
    input_on_key_wanted(view, head, &event, out);
}

static void input_thunk_sent(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    guest_input_sent event;
    memcpy(&event, payload, sizeof event);
    input_on_sent(view, head, &event, out);
}

static void input_thunk_failed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    guest_input_failed event;
    memcpy(&event, payload, sizeof event);
    input_on_failed(view, head, &event, out);
}

static void input_thunk_run_started(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                    ev_out *out) {
    guest_input_run_started event;
    memcpy(&event, payload, sizeof event);
    input_on_run_started(view, head, &event, out);
}

static void input_state_thunk_move_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_move_wanted event;
    memcpy(&event, payload, sizeof event);
    input_state_on_move_wanted(state, head, &event);
}

static void input_state_thunk_click_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_click_wanted event;
    memcpy(&event, payload, sizeof event);
    input_state_on_click_wanted(state, head, &event);
}

static void input_state_thunk_type_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_type_wanted event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    input_state_on_type_wanted(state, head, &event, tail);
}

static void input_state_thunk_blob_type_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_blob_type_wanted event;
    memcpy(&event, payload, sizeof event);
    input_state_on_blob_type_wanted(state, head, &event);
}

static void input_state_thunk_blob_key(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_blob_key event;
    memcpy(&event, payload, sizeof event);
    input_state_on_blob_key(state, head, &event);
}

static void input_state_thunk_key_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_key_wanted event;
    memcpy(&event, payload, sizeof event);
    input_state_on_key_wanted(state, head, &event);
}

static void input_state_thunk_pointer_move(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_pointer_move event;
    memcpy(&event, payload, sizeof event);
    input_state_on_pointer_move(state, head, &event);
}

static void input_state_thunk_button(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_button event;
    memcpy(&event, payload, sizeof event);
    input_state_on_button(state, head, &event);
}

static void input_state_thunk_key(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_key event;
    memcpy(&event, payload, sizeof event);
    input_state_on_key(state, head, &event);
}

static void input_state_thunk_sent(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_sent event;
    memcpy(&event, payload, sizeof event);
    input_state_on_sent(state, head, &event);
}

static void input_state_thunk_failed(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_failed event;
    memcpy(&event, payload, sizeof event);
    input_state_on_failed(state, head, &event);
}

static void input_state_thunk_caps_set(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_caps_set event;
    memcpy(&event, payload, sizeof event);
    input_state_on_caps_set(state, head, &event);
}

static void input_state_thunk_seed_set(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_seed_set event;
    memcpy(&event, payload, sizeof event);
    input_state_on_seed_set(state, head, &event);
}

static void input_state_thunk_frame_set(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_frame_set event;
    memcpy(&event, payload, sizeof event);
    input_state_on_frame_set(state, head, &event);
}

static void input_state_thunk_run_started(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_run_started event;
    memcpy(&event, payload, sizeof event);
    input_state_on_run_started(state, head, &event);
}

static void input_state_thunk_end_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    guest_input_end_wanted event;
    memcpy(&event, payload, sizeof event);
    input_state_on_end_wanted(state, head, &event);
}

static void input_state_thunk_console_locked(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_locked event;
    memcpy(&event, payload, sizeof event);
    input_state_on_console_locked(state, head, &event);
}

static void input_state_thunk_console_unlocked(void *state, const ev_head *head, const unsigned char *payload) {
    guest_console_unlocked event;
    memcpy(&event, payload, sizeof event);
    input_state_on_console_unlocked(state, head, &event);
}

static void input_state_thunk_monitor_down(void *state, const ev_head *head, const unsigned char *payload) {
    guest_monitor_down event;
    memcpy(&event, payload, sizeof event);
    input_state_on_monitor_down(state, head, &event);
}

static void input_state_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    input_state_on_started(state, head, &event);
}

static const ev_emit input_move_emits[] = {
    {.kind = GUEST_INPUT_POINTER_MOVE, .most = 1, .entry = &guest_input_pointer_move_entry},
    {.kind = GUEST_INPUT_REFUSED, .most = 1, .entry = &guest_input_refused_entry},
};

static const ev_emit input_click_emits[] = {
    {.kind = GUEST_INPUT_POINTER_MOVE, .most = 1, .entry = &guest_input_pointer_move_entry},
    {.kind = GUEST_INPUT_REFUSED, .most = 1, .entry = &guest_input_refused_entry},
};

static const ev_emit input_type_emits[] = {
    {.kind = GUEST_INPUT_KEY, .most = 1, .entry = &guest_input_key_entry},
    {.kind = GUEST_INPUT_REFUSED, .most = 1, .entry = &guest_input_refused_entry},
};

static const ev_emit input_key_emits[] = {
    {.kind = GUEST_INPUT_KEY, .most = 1, .entry = &guest_input_key_entry},
    {.kind = GUEST_INPUT_REFUSED, .most = 1, .entry = &guest_input_refused_entry},
};

static const ev_emit input_blob_type_emits[] = {
    {.kind = GUEST_INPUT_BLOB_KEY, .most = 1, .entry = &guest_input_blob_key_entry},
    {.kind = GUEST_INPUT_REFUSED, .most = 1, .entry = &guest_input_refused_entry},
};

static const ev_emit input_sent_emits[] = {
    {.kind = GUEST_INPUT_POINTER_MOVE, .most = 1, .entry = &guest_input_pointer_move_entry},
    {.kind = GUEST_INPUT_BUTTON, .most = 1, .entry = &guest_input_button_entry},
    {.kind = GUEST_INPUT_KEY, .most = 1, .entry = &guest_input_key_entry},
    {.kind = GUEST_INPUT_BLOB_KEY, .most = 1, .entry = &guest_input_blob_key_entry},
    {.kind = GUEST_INPUT_DONE, .most = 1, .entry = &guest_input_done_entry},
};

static const ev_emit input_failed_emits[] = {
    {.kind = GUEST_INPUT_REFUSED, .most = 1, .entry = &guest_input_refused_entry},
};

static const ev_emit input_run_emits[] = {
    {.kind = GUEST_INPUT_REFUSED, .most = 1, .entry = &guest_input_refused_entry},
};

static const ev_handler input_handlers[] = {
    {.kind = GUEST_INPUT_MOVE_WANTED, .least = sizeof(guest_input_move_wanted),
     .entry = &guest_input_move_wanted_entry, .handle = input_thunk_move_wanted,
     .emits = input_move_emits, .emit_count = sizeof input_move_emits / sizeof input_move_emits[0]},
    {.kind = GUEST_INPUT_CLICK_WANTED, .least = sizeof(guest_input_click_wanted),
     .entry = &guest_input_click_wanted_entry, .handle = input_thunk_click_wanted,
     .emits = input_click_emits, .emit_count = sizeof input_click_emits / sizeof input_click_emits[0]},
    {.kind = GUEST_INPUT_TYPE_WANTED, .least = sizeof(guest_input_type_wanted),
     .entry = &guest_input_type_wanted_entry, .handle = input_thunk_type_wanted,
     .emits = input_type_emits, .emit_count = sizeof input_type_emits / sizeof input_type_emits[0]},
    {.kind = GUEST_INPUT_BLOB_TYPE_WANTED, .least = sizeof(guest_input_blob_type_wanted),
     .entry = &guest_input_blob_type_wanted_entry, .handle = input_thunk_blob_type_wanted,
     .emits = input_blob_type_emits, .emit_count = sizeof input_blob_type_emits / sizeof input_blob_type_emits[0]},
    {.kind = GUEST_INPUT_KEY_WANTED, .least = sizeof(guest_input_key_wanted),
     .entry = &guest_input_key_wanted_entry, .handle = input_thunk_key_wanted,
     .emits = input_key_emits, .emit_count = sizeof input_key_emits / sizeof input_key_emits[0]},
    {.kind = GUEST_INPUT_SENT, .least = sizeof(guest_input_sent),
     .entry = &guest_input_sent_entry, .handle = input_thunk_sent,
     .emits = input_sent_emits, .emit_count = sizeof input_sent_emits / sizeof input_sent_emits[0]},
    {.kind = GUEST_INPUT_FAILED, .least = sizeof(guest_input_failed),
     .entry = &guest_input_failed_entry, .handle = input_thunk_failed,
     .emits = input_failed_emits, .emit_count = sizeof input_failed_emits / sizeof input_failed_emits[0]},
    {.kind = GUEST_INPUT_RUN_STARTED, .least = sizeof(guest_input_run_started),
     .entry = &guest_input_run_started_entry, .handle = input_thunk_run_started,
     .emits = input_run_emits, .emit_count = sizeof input_run_emits / sizeof input_run_emits[0]},
};

static const ev_fold input_state_folds[] = {
    {.kind = GUEST_INPUT_MOVE_WANTED, .least = sizeof(guest_input_move_wanted),
     .entry = &guest_input_move_wanted_entry, .fold = input_state_thunk_move_wanted},
    {.kind = GUEST_INPUT_CLICK_WANTED, .least = sizeof(guest_input_click_wanted),
     .entry = &guest_input_click_wanted_entry, .fold = input_state_thunk_click_wanted},
    {.kind = GUEST_INPUT_TYPE_WANTED, .least = sizeof(guest_input_type_wanted),
     .entry = &guest_input_type_wanted_entry, .fold = input_state_thunk_type_wanted},
    {.kind = GUEST_INPUT_BLOB_TYPE_WANTED, .least = sizeof(guest_input_blob_type_wanted),
     .entry = &guest_input_blob_type_wanted_entry, .fold = input_state_thunk_blob_type_wanted},
    {.kind = GUEST_INPUT_BLOB_KEY, .least = sizeof(guest_input_blob_key),
     .entry = &guest_input_blob_key_entry, .fold = input_state_thunk_blob_key},
    {.kind = GUEST_INPUT_KEY_WANTED, .least = sizeof(guest_input_key_wanted),
     .entry = &guest_input_key_wanted_entry, .fold = input_state_thunk_key_wanted},
    {.kind = GUEST_INPUT_POINTER_MOVE, .least = sizeof(guest_input_pointer_move),
     .entry = &guest_input_pointer_move_entry, .fold = input_state_thunk_pointer_move},
    {.kind = GUEST_INPUT_BUTTON, .least = sizeof(guest_input_button),
     .entry = &guest_input_button_entry, .fold = input_state_thunk_button},
    {.kind = GUEST_INPUT_KEY, .least = sizeof(guest_input_key),
     .entry = &guest_input_key_entry, .fold = input_state_thunk_key},
    {.kind = GUEST_INPUT_SENT, .least = sizeof(guest_input_sent),
     .entry = &guest_input_sent_entry, .fold = input_state_thunk_sent},
    {.kind = GUEST_INPUT_FAILED, .least = sizeof(guest_input_failed),
     .entry = &guest_input_failed_entry, .fold = input_state_thunk_failed},
    {.kind = GUEST_INPUT_CAPS_SET, .least = sizeof(guest_input_caps_set),
     .entry = &guest_input_caps_set_entry, .fold = input_state_thunk_caps_set},
    {.kind = GUEST_INPUT_SEED_SET, .least = sizeof(guest_input_seed_set),
     .entry = &guest_input_seed_set_entry, .fold = input_state_thunk_seed_set},
    {.kind = GUEST_INPUT_FRAME_SET, .least = sizeof(guest_input_frame_set),
     .entry = &guest_input_frame_set_entry, .fold = input_state_thunk_frame_set},
    {.kind = GUEST_INPUT_RUN_STARTED, .least = sizeof(guest_input_run_started),
     .entry = &guest_input_run_started_entry, .fold = input_state_thunk_run_started},
    {.kind = GUEST_INPUT_END_WANTED, .least = sizeof(guest_input_end_wanted),
     .entry = &guest_input_end_wanted_entry, .fold = input_state_thunk_end_wanted},
    {.kind = GUEST_CONSOLE_LOCKED, .least = sizeof(guest_console_locked),
     .entry = &guest_console_locked_entry, .fold = input_state_thunk_console_locked},
    {.kind = GUEST_CONSOLE_UNLOCKED, .least = sizeof(guest_console_unlocked),
     .entry = &guest_console_unlocked_entry, .fold = input_state_thunk_console_unlocked},
    {.kind = GUEST_MONITOR_DOWN, .least = sizeof(guest_monitor_down),
     .entry = &guest_monitor_down_entry, .fold = input_state_thunk_monitor_down},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started),
     .entry = &ev_rt_started_entry, .fold = input_state_thunk_started},
};

static const ev_selector input_selectors[] = {
    {.name = "guest.input", .offset = 0, .bytes = sizeof(input_state),
     .folds = input_state_folds, .fold_count = sizeof input_state_folds / sizeof input_state_folds[0]},
};

static const ev_read input_reads[] = {
    {.selector = "guest.input", .bytes = sizeof(input_state)},
};

const ev_module input_module = {
    .name = "guest.input",
    .handlers = input_handlers,
    .handler_count = sizeof input_handlers / sizeof input_handlers[0],
    .reads = input_reads,
    .read_count = sizeof input_reads / sizeof input_reads[0],
    .selectors = input_selectors,
    .selector_count = sizeof input_selectors / sizeof input_selectors[0],
    .state_bytes = sizeof(input_state),
};

const input_state *input_read_state(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(input_state));
}

bool input_emit_pointer_move(ev_out *out, const guest_input_pointer_move *event) {
    unsigned char *payload = ev_reserve(out, GUEST_INPUT_POINTER_MOVE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool input_emit_button(ev_out *out, const guest_input_button *event) {
    unsigned char *payload = ev_reserve(out, GUEST_INPUT_BUTTON, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool input_emit_key(ev_out *out, const guest_input_key *event) {
    unsigned char *payload = ev_reserve(out, GUEST_INPUT_KEY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool input_emit_blob_key(ev_out *out, const guest_input_blob_key *event) {
    unsigned char *payload = ev_reserve(out, GUEST_INPUT_BLOB_KEY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool input_emit_guest_input_refused(ev_out *out, const guest_input_refused *event) {
    unsigned char *payload = ev_reserve(out, GUEST_INPUT_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool input_emit_input_done(ev_out *out, const guest_input_done *event) {
    unsigned char *payload = ev_reserve(out, GUEST_INPUT_DONE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
