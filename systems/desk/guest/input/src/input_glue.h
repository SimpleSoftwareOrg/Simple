#ifndef SYSTEMS_DESK_GUEST_INPUT_SRC_INPUT_GLUE_H
#define SYSTEMS_DESK_GUEST_INPUT_SRC_INPUT_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/desk/guest/input/input.h"

typedef struct input_problem {
    uint16_t reason;
    uint16_t detail;
} input_problem;

__attribute__((warn_unused_result)) const input_state *input_read_state(const ev_view *view);

__attribute__((warn_unused_result)) bool input_emit_pointer_move(ev_out *out, const guest_input_pointer_move *event);
__attribute__((warn_unused_result)) bool input_emit_button(ev_out *out, const guest_input_button *event);
__attribute__((warn_unused_result)) bool input_emit_key(ev_out *out, const guest_input_key *event);
__attribute__((warn_unused_result)) bool input_emit_blob_key(ev_out *out, const guest_input_blob_key *event);
__attribute__((warn_unused_result)) bool input_emit_guest_input_refused(ev_out *out, const guest_input_refused *event);
__attribute__((warn_unused_result)) bool input_emit_input_done(ev_out *out, const guest_input_done *event);
__attribute__((warn_unused_result)) uint16_t input_detail_u16(uint32_t value);

__attribute__((warn_unused_result)) bool input_is_refused_chord(uint16_t key_code, uint8_t modifiers);
__attribute__((warn_unused_result)) bool input_text_valid(const uint8_t *bytes, uint32_t length);
__attribute__((warn_unused_result)) bool input_text_fits_field(const uint8_t *bytes, uint32_t length);
__attribute__((warn_unused_result)) input_problem input_key_wanted_problem(const guest_input_key_wanted *event);
void input_fill_key_chord(const guest_input_key_wanted *event, input_key_step *queue, uint32_t *count);

__attribute__((warn_unused_result)) uint64_t input_effective_next_req(const input_state *state);

__attribute__((warn_unused_result)) int64_t input_floor_day(int64_t time_us);
__attribute__((warn_unused_result)) bool input_day_advances(const input_state *state, int64_t time_us, int64_t *new_day);
void input_apply_day(input_state *state, int64_t time_us);
__attribute__((warn_unused_result)) uint32_t input_site_submits(const input_state *state, uint16_t site_id, bool *full_new);
void input_record_submit(input_state *state, uint16_t site_id);

__attribute__((warn_unused_result)) input_problem input_cap_problem(const input_state *state, int64_t time_us, uint16_t site_id, uint8_t flags);
__attribute__((warn_unused_result)) input_problem input_move_problem(const input_state *state, const ev_head *head, const guest_input_move_wanted *event);
__attribute__((warn_unused_result)) input_problem input_click_problem(const input_state *state, const ev_head *head, const guest_input_click_wanted *event);
__attribute__((warn_unused_result)) input_problem input_type_problem(const input_state *state, const ev_head *head, const uint8_t *tail, uint32_t len);
__attribute__((warn_unused_result)) input_problem input_blob_type_problem(const input_state *state, const ev_head *head,
                                                                          const guest_input_blob_type_wanted *event);
__attribute__((warn_unused_result)) input_problem input_key_problem(const input_state *state, const ev_head *head, const guest_input_key_wanted *event);
__attribute__((warn_unused_result)) input_problem input_run_problem(const input_state *state, const ev_head *head);

void input_on_move_wanted(const ev_view *view, const ev_head *head, const guest_input_move_wanted *event, ev_out *out);
void input_on_click_wanted(const ev_view *view, const ev_head *head, const guest_input_click_wanted *event,
                           ev_out *out);
void input_on_type_wanted(const ev_view *view, const ev_head *head, const guest_input_type_wanted *event, ev_out *out);
void input_on_blob_type_wanted(const ev_view *view, const ev_head *head, const guest_input_blob_type_wanted *event,
                               ev_out *out);
void input_on_key_wanted(const ev_view *view, const ev_head *head, const guest_input_key_wanted *event, ev_out *out);
void input_on_sent(const ev_view *view, const ev_head *head, const guest_input_sent *event, ev_out *out);
void input_on_failed(const ev_view *view, const ev_head *head, const guest_input_failed *event, ev_out *out);
void input_on_run_started(const ev_view *view, const ev_head *head, const guest_input_run_started *event, ev_out *out);

void input_state_on_move_wanted(input_state *state, const ev_head *head, const guest_input_move_wanted *event);
void input_state_on_click_wanted(input_state *state, const ev_head *head, const guest_input_click_wanted *event);
void input_state_on_type_wanted(input_state *state, const ev_head *head, const guest_input_type_wanted *event,
                                ev_bytes tail);
void input_state_on_blob_type_wanted(input_state *state, const ev_head *head,
                                     const guest_input_blob_type_wanted *event);
void input_state_on_key_wanted(input_state *state, const ev_head *head, const guest_input_key_wanted *event);
void input_state_on_pointer_move(input_state *state, const ev_head *head, const guest_input_pointer_move *event);
void input_state_on_button(input_state *state, const ev_head *head, const guest_input_button *event);
void input_state_on_key(input_state *state, const ev_head *head, const guest_input_key *event);
void input_state_on_blob_key(input_state *state, const ev_head *head, const guest_input_blob_key *event);
void input_state_on_sent(input_state *state, const ev_head *head, const guest_input_sent *event);
void input_state_on_failed(input_state *state, const ev_head *head, const guest_input_failed *event);
void input_state_on_caps_set(input_state *state, const ev_head *head, const guest_input_caps_set *event);
void input_state_on_seed_set(input_state *state, const ev_head *head, const guest_input_seed_set *event);
void input_state_on_frame_set(input_state *state, const ev_head *head, const guest_input_frame_set *event);
void input_state_on_end_wanted(input_state *state, const ev_head *head, const guest_input_end_wanted *event);
void input_state_on_console_locked(input_state *state, const ev_head *head, const guest_console_locked *event);
void input_state_on_console_unlocked(input_state *state, const ev_head *head, const guest_console_unlocked *event);
void input_state_on_monitor_down(input_state *state, const ev_head *head, const guest_monitor_down *event);
void input_state_on_started(input_state *state, const ev_head *head, const ev_started *event);
void input_state_on_run_started(input_state *state, const ev_head *head, const guest_input_run_started *event);

#endif
