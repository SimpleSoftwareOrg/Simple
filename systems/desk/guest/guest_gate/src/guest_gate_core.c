#include <stddef.h>

#include "systems/desk/guest/guest_gate/src/guest_gate_internal.h"

static void guest_gate_fail_locked(ev_out *out, uint64_t request_id) {
    guest_input_failed failed = {.request_id = request_id, .error_code = GUEST_GATE_ERR_LOCKED, .reserved = {0}};
    (void)guest_gate_emit_input_failed(out, &failed);
}

void guest_gate_on_pointer_move(const ev_view *view, const ev_head *head,
                                const guest_input_pointer_move *event, ev_out *out) {
    const guest_gate_state *state = guest_gate_read_state(view);
    (void)head;
    if (guest_gate_is_locked(state)) {
        guest_gate_fail_locked(out, event->request_id);
        return;
    }
    (void)guest_gate_emit_driver_move(out, event);
}

void guest_gate_on_button(const ev_view *view, const ev_head *head,
                          const guest_input_button *event, ev_out *out) {
    const guest_gate_state *state = guest_gate_read_state(view);
    (void)head;
    if (guest_gate_is_locked(state)) {
        guest_gate_fail_locked(out, event->request_id);
        return;
    }
    (void)guest_gate_emit_driver_button(out, event);
}

void guest_gate_on_key(const ev_view *view, const ev_head *head,
                       const guest_input_key *event, ev_out *out) {
    const guest_gate_state *state = guest_gate_read_state(view);
    (void)head;
    if (guest_gate_is_locked(state)) {
        guest_gate_fail_locked(out, event->request_id);
        return;
    }
    (void)guest_gate_emit_driver_key(out, event);
}

void guest_gate_on_blob_key(const ev_view *view, const ev_head *head,
                            const guest_input_blob_key *event, ev_out *out) {
    const guest_gate_state *state = guest_gate_read_state(view);
    (void)head;
    if (guest_gate_is_locked(state)) {
        guest_gate_fail_locked(out, event->request_id);
        return;
    }
    (void)guest_gate_emit_driver_blob_key(out, event);
}

void guest_gate_state_on_locked(guest_gate_state *state, const ev_head *head,
                                const guest_console_locked *event) {
    (void)head;
    (void)event;
    state->locked = 1u;
}

void guest_gate_state_on_unlocked(guest_gate_state *state, const ev_head *head,
                                  const guest_console_unlocked *event) {
    (void)head;
    (void)event;
    state->locked = 0u;
}

bool guest_gate_is_locked(const guest_gate_state *state) {
    return state == NULL || state->locked != 0u;
}
