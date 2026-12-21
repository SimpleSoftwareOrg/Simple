#ifndef SYSTEMS_DESK_WORK_VERIFY_SRC_VERIFY_GLUE_H
#define SYSTEMS_DESK_WORK_VERIFY_SRC_VERIFY_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/verify/verify.h"

enum {
    VERIFY_SLOT_INPUT_CLICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    VERIFY_SLOT_INPUT_TYPE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    VERIFY_SLOT_INPUT_KEY = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    VERIFY_SLOT_SCREEN_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    VERIFY_SLOT_SCREEN_FRAME = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    VERIFY_SLOT_CONSOLE_LOCKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    VERIFY_SLOT_CONSOLE_UNLOCKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    VERIFY_SLOT_INPUT_MOVE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    VERIFY_SLOT_CLOCK_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    VERIFY_SLOT_CLOCK_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9
};

typedef struct verify_gate_spec {
    uint8_t open;
    uint8_t refuse_code;
    uint8_t result;
    uint8_t sub_reason;
    uint8_t next_action;
} verify_gate_spec;

typedef struct verify_pv_end_spec {
    uint8_t passed;
    uint8_t stop_reason;
    uint8_t field_code;
} verify_pv_end_spec;

typedef struct verify_rb_end_spec {
    uint8_t result;
    uint8_t next_action;
    uint8_t stop_reason;
    uint16_t tries_done;
} verify_rb_end_spec;

const verify_state *verify_read_state(const ev_view *view);
bool verify_question_ignored(uint8_t question_kind);

bool verify_emit_preview_asked(ev_out *out, const work_preview_asked *event);
bool verify_emit_preview_ended(ev_out *out, const work_preview_ended *event);
bool verify_emit_verify_asked(ev_out *out, const work_verify_asked *event);
bool verify_emit_gate_opened(ev_out *out, const work_gate_opened *event);
bool verify_emit_gate_refused(ev_out *out, const work_gate_refused *event);
bool verify_emit_gate_result(ev_out *out, const work_gate_result *event);
bool verify_emit_readback_started(ev_out *out, const work_readback_started *event);
unsigned char *verify_emit_readback_ended(ev_out *out, const work_readback_ended *event, uint32_t tail_bytes);
bool verify_emit_rejected(ev_out *out, const work_rejected *event);
bool verify_emit_move(ev_out *out, const guest_input_move_wanted *event);
bool verify_emit_click(ev_out *out, const guest_input_click_wanted *event);
unsigned char *verify_emit_type(ev_out *out, const guest_input_type_wanted *event, uint32_t tail_bytes);
bool verify_emit_key(ev_out *out, const guest_input_key_wanted *event);
bool verify_emit_screen_wanted(ev_out *out, const guest_screen_wanted *event);

bool verify_preview_header_ok(const work_preview_fields *header, uint32_t tail_bytes);
bool verify_preview_tail_ok(const unsigned char *tail, uint32_t tail_bytes, uint16_t count);
bool verify_preview_refs_ok(const work_field_ref *refs, uint16_t count);
bool verify_typed_fields_ok(const work_typed_fields *header, ev_bytes tail);
bool verify_find_typed_diff(const verify_state *state, const work_preview_fields *header,
                            const unsigned char *tail, uint16_t *out_pair);
bool verify_readback_header_ok(const work_readback_loaded *header, uint32_t tail_bytes);
bool verify_readback_tail_ok(const unsigned char *tail, uint32_t tail_bytes, uint16_t count);
bool verify_readback_steps_ok(const work_step *steps, uint16_t count);
uint32_t verify_add_ticks_sat(uint32_t base, uint32_t delta);
uint16_t verify_effective_max_tries(uint16_t value);
uint16_t verify_effective_spacing(uint16_t value);
bool verify_step_in_mask(uint64_t mask, uint16_t step_index);
bool verify_hash_equal(const uint8_t first[WORK_HASH_BYTES], const uint8_t second[WORK_HASH_BYTES]);

void verify_emit_reject(ev_out *out, uint32_t run_id, uint16_t reason, uint16_t detail);
void verify_emit_gate_decision(const verify_state *state, ev_out *out, verify_gate_spec spec);
void verify_evaluate_gate(const verify_state *state, ev_out *out, bool preview_ok_now, bool lock_now);
void verify_close_gate(const verify_state *state, ev_out *out, uint8_t refuse_code);

void verify_preview_start(const verify_state *state, const work_preview_fields *header,
                          const unsigned char *tail, ev_out *out);
void verify_preview_answer(const verify_state *state, const work_verify_answered *event, ev_out *out);
void verify_preview_timeout(const verify_state *state, ev_out *out);

void verify_readback_begin(const verify_state *state, ev_out *out, uint8_t trigger);
void verify_readback_begin_ex(const verify_state *state, ev_out *out, uint8_t trigger, bool emit_missing);
void verify_readback_emit_end(const verify_state *state, ev_out *out, verify_rb_end_spec spec,
                              const uint8_t frame_hash[WORK_HASH_BYTES]);
void verify_readback_on_tick(const verify_state *state, uint32_t delta, ev_out *out);
void verify_readback_on_frame(const verify_state *state, const work_guest_screen_frame *event, ev_out *out);
void verify_readback_answer(const verify_state *state, const work_verify_answered *event, ev_out *out);
bool verify_readback_emit_step(const verify_state *state, uint16_t step_index, ev_out *out);

void verify_wake_after_step(const verify_state *state, ev_out *out);
void verify_wake_after_start(ev_out *out);
void verify_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void verify_on_console_unlocked(const ev_view *view, const ev_head *head, const guest_console_unlocked *event,
                                ev_out *out);
void verify_on_verify_timeout_set(const ev_view *view, const ev_head *head, const work_verify_timeout_set *event,
                                  ev_out *out);
bool verify_handle_tick(const verify_state *state, uint32_t rb_delta, uint32_t verify_delta, ev_out *out);
void verify_fold_tick(verify_state *state, uint32_t rb_delta, uint32_t verify_delta);
void verify_fold_defer_from_active(verify_state *state, uint8_t trigger);
void verify_state_on_clock_tick(verify_state *state, const ev_head *head, const clock_tick *event);
void verify_state_on_clock_wake(verify_state *state, const ev_head *head, const clock_wake *event);
void verify_state_on_started(verify_state *state, const ev_head *head, const ev_started *event);
void verify_state_on_step_ended(verify_state *state, const ev_head *head, const work_step_ended *event);
void verify_state_on_verify_timeout_set(verify_state *state, const ev_head *head,
                                        const work_verify_timeout_set *event);
void verify_state_on_rb_wait_set(verify_state *state, const ev_head *head, const work_readback_wait_set *event);

void verify_on_readback_loaded(const ev_view *view, const ev_head *head, const work_readback_loaded *event,
                               ev_out *out);
void verify_on_preview_fields(const ev_view *view, const ev_head *head, const work_preview_fields *event,
                              ev_out *out);
void verify_on_verify_answered(const ev_view *view, const ev_head *head, const work_verify_answered *event,
                               ev_out *out);
void verify_on_verify_replied(const ev_view *view, const ev_head *head, const work_verify_replied *event,
                              ev_out *out);
void verify_on_step_started(const ev_view *view, const ev_head *head, const work_step_started *event, ev_out *out);
void verify_on_step_ended(const ev_view *view, const ev_head *head, const work_step_ended *event, ev_out *out);
void verify_on_run_ended(const ev_view *view, const ev_head *head, const work_run_ended *event, ev_out *out);
void verify_on_tick(const ev_view *view, const ev_head *head, const work_tick *event, ev_out *out);
void verify_on_screen_frame(const ev_view *view, const ev_head *head, const work_guest_screen_frame *event, ev_out *out);
void verify_on_readback_address(const ev_view *view, const ev_head *head, const work_readback_address *event,
                                ev_out *out);
void verify_on_console_locked(const ev_view *view, const ev_head *head, const work_guest_console_locked *event,
                              ev_out *out);
void verify_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void verify_state_on_playbook(verify_state *state, const ev_head *head, const work_playbook_loaded *event,
                              ev_bytes tail);
void verify_state_on_readback_loaded(verify_state *state, const ev_head *head, const work_readback_loaded *event,
                                     ev_bytes tail);
void verify_state_on_run_started(verify_state *state, const ev_head *head, const work_run_started *event);
void verify_state_on_typed_content(verify_state *state, const ev_head *head, const work_typed_content *event);
void verify_state_on_typed_fields(verify_state *state, const ev_head *head, const work_typed_fields *event,
                                  ev_bytes tail);
void verify_state_on_preview_fields(verify_state *state, const ev_head *head, const work_preview_fields *event,
                                    ev_bytes tail);
void verify_state_on_preview_asked(verify_state *state, const ev_head *head, const work_preview_asked *event);
void verify_state_on_preview_ended(verify_state *state, const ev_head *head, const work_preview_ended *event);
void verify_state_on_gate_opened(verify_state *state, const ev_head *head, const work_gate_opened *event);
void verify_state_on_gate_refused(verify_state *state, const ev_head *head, const work_gate_refused *event);
void verify_state_on_gate_result(verify_state *state, const ev_head *head, const work_gate_result *event);
void verify_state_on_step_started(verify_state *state, const ev_head *head, const work_step_started *event);
void verify_state_on_run_ended(verify_state *state, const ev_head *head, const work_run_ended *event);
void verify_state_on_verify_asked(verify_state *state, const ev_head *head, const work_verify_asked *event);
void verify_state_on_verify_answered(verify_state *state, const ev_head *head, const work_verify_answered *event);
void verify_state_on_verify_replied(verify_state *state, const ev_head *head, const work_verify_replied *event);
void verify_state_on_readback_started(verify_state *state, const ev_head *head, const work_readback_started *event);
void verify_state_on_readback_address(verify_state *state, const ev_head *head, const work_readback_address *event,
                                      ev_bytes tail);
void verify_state_on_readback_ended(verify_state *state, const ev_head *head, const work_readback_ended *event,
                                    ev_bytes tail);
void verify_state_on_tick(verify_state *state, const ev_head *head, const work_tick *event);
void verify_state_on_screen_frame(verify_state *state, const ev_head *head, const work_guest_screen_frame *event);
void verify_state_on_console_locked(verify_state *state, const ev_head *head, const work_guest_console_locked *event);
void verify_state_on_console_unlocked(verify_state *state, const ev_head *head, const guest_console_unlocked *event);

#endif
