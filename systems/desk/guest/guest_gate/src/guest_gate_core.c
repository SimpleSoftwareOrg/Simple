#include <stddef.h>

#include "systems/desk/guest/guest_gate/src/guest_gate_internal.h"
#include "systems/desk/shared/key_plan/key_plan.h"

static void guest_gate_fail(ev_out *out, uint64_t request_id, uint32_t error_code) {
    guest_input_failed failed = {.request_id = request_id, .error_code = error_code, .reserved = {0}};
    (void)guest_gate_emit_input_failed(out, &failed);
}

static uint8_t guest_gate_key_mod_bit(uint16_t key_code) {
    if (key_code == GUEST_KEY_SHIFT) return GUEST_MOD_SHIFT;
    if (key_code == GUEST_KEY_CTRL) return GUEST_MOD_CTRL;
    if (key_code == GUEST_KEY_ALT) return GUEST_MOD_ALT;
    if (key_code == GUEST_KEY_SUPER) return GUEST_MOD_SUPER;
    return 0u;
}

static bool guest_gate_modifier_allowed(const guest_gate_state *state, uint16_t key_code) {
    bool others = (state->held_mods & ~GUEST_MOD_SHIFT) != 0u;
    if (key_code == GUEST_KEY_CTRL || key_code == GUEST_KEY_ALT) return state->held_mods == 0u && state->alt_right == 0u;
    if (key_code == GUEST_KEY_ALT_RIGHT) return !others;
    return !others || (state->held_mods == GUEST_MOD_CTRL && state->alt_right == 0u);
}

static bool guest_gate_plain_key_allowed(const guest_gate_state *state, uint16_t key_code) {
    if (key_code < GUEST_KEY_A || key_code > GUEST_KEY_ARROW_RIGHT) return false;
    if ((state->held_mods & ~GUEST_MOD_SHIFT) != 0u) return false;
    if (state->alt_right != 0u) return key_plan_layout_key(key_code);
    if (key_code == GUEST_KEY_ENTER) return (state->held_mods & GUEST_MOD_SHIFT) != 0u || state->enter_asked != 0u;
    if ((state->held_mods & GUEST_MOD_SHIFT) != 0u) return key_code == GUEST_KEY_TAB || key_code <= GUEST_KEY_SLASH;
    return true;
}

static bool guest_gate_modifier_key(uint16_t key_code) {
    return key_code == GUEST_KEY_SHIFT || key_code == GUEST_KEY_CTRL || key_code == GUEST_KEY_ALT ||
           key_code == GUEST_KEY_ALT_RIGHT;
}

static bool guest_gate_key_allowed(const guest_gate_state *state, uint16_t key_code) {
    if (guest_gate_modifier_key(key_code)) return guest_gate_modifier_allowed(state, key_code);
    if (state->held_mods == GUEST_MOD_ALT) return state->alt_right == 0u && key_code == GUEST_KEY_HOME;
    if ((state->held_mods & GUEST_MOD_CTRL) != 0u) {
        return state->held_mods == (GUEST_MOD_CTRL | GUEST_MOD_SHIFT) && state->alt_right == 0u && key_code == GUEST_KEY_U;
    }
    return guest_gate_plain_key_allowed(state, key_code);
}

void guest_gate_on_pointer_move(const ev_view *view, const ev_head *head,
                                const guest_input_pointer_move *event, ev_out *out) {
    const guest_gate_state *state = guest_gate_read_state(view);
    (void)head;
    if (guest_gate_is_locked(state)) {
        guest_gate_fail(out, event->request_id, GUEST_GATE_ERR_LOCKED);
        return;
    }
    (void)guest_gate_emit_driver_move(out, event);
}

void guest_gate_on_button(const ev_view *view, const ev_head *head,
                          const guest_input_button *event, ev_out *out) {
    const guest_gate_state *state = guest_gate_read_state(view);
    (void)head;
    if (guest_gate_is_locked(state)) {
        guest_gate_fail(out, event->request_id, GUEST_GATE_ERR_LOCKED);
        return;
    }
    (void)guest_gate_emit_driver_button(out, event);
}

void guest_gate_on_key(const ev_view *view, const ev_head *head,
                       const guest_input_key *event, ev_out *out) {
    const guest_gate_state *state = guest_gate_read_state(view);
    (void)head;
    if (guest_gate_is_locked(state)) {
        guest_gate_fail(out, event->request_id, GUEST_GATE_ERR_LOCKED);
        return;
    }
    if (event->pressed != 0u && !guest_gate_key_allowed(state, event->key_code)) {
        guest_gate_fail(out, event->request_id, GUEST_GATE_ERR_CHORD);
        return;
    }
    (void)guest_gate_emit_driver_key(out, event);
}

void guest_gate_on_blob_key(const ev_view *view, const ev_head *head,
                            const guest_input_blob_key *event, ev_out *out) {
    const guest_gate_state *state = guest_gate_read_state(view);
    (void)head;
    if (guest_gate_is_locked(state)) {
        guest_gate_fail(out, event->request_id, GUEST_GATE_ERR_LOCKED);
        return;
    }
    (void)guest_gate_emit_driver_blob_key(out, event);
}

void guest_gate_state_on_locked(guest_gate_state *state, const ev_head *head,
                                const guest_console_locked *event) {
    (void)head;
    (void)event;
    state->locked = 1u;
    state->enter_asked = 0u;
    state->held_mods = 0u;
    state->alt_right = 0u;
}

void guest_gate_state_on_unlocked(guest_gate_state *state, const ev_head *head,
                                  const guest_console_unlocked *event) {
    (void)head;
    (void)event;
    state->locked = 0u;
}

void guest_gate_state_on_driver_key(guest_gate_state *state, const ev_head *head,
                                    const guest_input_key *event) {
    uint8_t bit = guest_gate_key_mod_bit(event->key_code);
    (void)head;
    if (event->key_code == GUEST_KEY_ENTER && event->pressed != 0u) state->enter_asked = 0u;
    if (event->key_code == GUEST_KEY_ALT_RIGHT) state->alt_right = event->pressed != 0u ? 1u : 0u;
    if (bit == 0u) return;
    if (event->pressed != 0u) state->held_mods |= bit;
    else if ((state->held_mods & bit) != 0u) state->held_mods -= bit;
}

void guest_gate_state_on_input_failed(guest_gate_state *state, const ev_head *head,
                                      const guest_input_failed *event) {
    (void)head;
    state->enter_asked = 0u;
    if (event->error_code == GUEST_GATE_ERR_CHORD) return;
    state->held_mods = 0u;
    state->alt_right = 0u;
}

void guest_gate_state_on_run_started(guest_gate_state *state, const ev_head *head,
                                     const guest_input_run_started *event) {
    (void)head;
    (void)event;
    state->enter_asked = 0u;
    state->held_mods = 0u;
    state->alt_right = 0u;
}

void guest_gate_state_on_key_wanted(guest_gate_state *state, const ev_head *head,
                                    const guest_input_key_wanted *event) {
    (void)head;
    state->enter_asked = event->key_code == GUEST_KEY_ENTER && event->modifiers == 0u ? 1u : 0u;
}

void guest_gate_state_on_input_refused(guest_gate_state *state, const ev_head *head,
                                       const guest_input_refused *event) {
    (void)head;
    (void)event;
    state->enter_asked = 0u;
}

uint32_t guest_gate_launch_arguments(const guest_launch_settings *settings, char *buffer,
                                    uint32_t buffer_bytes, uint32_t *arg_count) {
    return guest_launch_build(settings, buffer, buffer_bytes, arg_count);
}

bool guest_gate_is_locked(const guest_gate_state *state) {
    return state == NULL || state->locked != 0u;
}

uint8_t guest_gate_held_mods(const guest_gate_state *state) {
    return state == NULL ? 0u : state->held_mods;
}
