#ifndef SYSTEMS_DESK_GUEST_GUEST_GATE_SRC_GUEST_GATE_INTERNAL_H
#define SYSTEMS_DESK_GUEST_GUEST_GATE_SRC_GUEST_GATE_INTERNAL_H

#include <stdbool.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/desk/guest/guest_gate/guest_gate.h"

__attribute__((warn_unused_result)) const guest_gate_state *guest_gate_read_state(const ev_view *view);
__attribute__((warn_unused_result)) bool guest_gate_emit_driver_move(ev_out *out, const guest_input_pointer_move *event);
__attribute__((warn_unused_result)) bool guest_gate_emit_driver_button(ev_out *out, const guest_input_button *event);
__attribute__((warn_unused_result)) bool guest_gate_emit_driver_key(ev_out *out, const guest_input_key *event);
__attribute__((warn_unused_result)) bool guest_gate_emit_driver_blob_key(ev_out *out, const guest_input_blob_key *event);
__attribute__((warn_unused_result)) bool guest_gate_emit_input_failed(ev_out *out, const guest_input_failed *event);

void guest_gate_on_pointer_move(const ev_view *view, const ev_head *head,
                                const guest_input_pointer_move *event, ev_out *out);
void guest_gate_on_button(const ev_view *view, const ev_head *head,
                          const guest_input_button *event, ev_out *out);
void guest_gate_on_key(const ev_view *view, const ev_head *head,
                       const guest_input_key *event, ev_out *out);
void guest_gate_on_blob_key(const ev_view *view, const ev_head *head,
                            const guest_input_blob_key *event, ev_out *out);

void guest_gate_state_on_locked(guest_gate_state *state, const ev_head *head,
                                const guest_console_locked *event);
void guest_gate_state_on_unlocked(guest_gate_state *state, const ev_head *head,
                                  const guest_console_unlocked *event);
void guest_gate_state_on_driver_key(guest_gate_state *state, const ev_head *head,
                                    const guest_input_key *event);
void guest_gate_state_on_input_failed(guest_gate_state *state, const ev_head *head,
                                      const guest_input_failed *event);
void guest_gate_state_on_run_started(guest_gate_state *state, const ev_head *head,
                                     const guest_input_run_started *event);
void guest_gate_state_on_key_wanted(guest_gate_state *state, const ev_head *head,
                                    const guest_input_key_wanted *event);
void guest_gate_state_on_input_refused(guest_gate_state *state, const ev_head *head,
                                       const guest_input_refused *event);

#endif
