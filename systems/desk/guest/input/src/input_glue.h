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

const input_state *input_read_state(const ev_view *view);

bool input_emit_pointer_move(ev_out *out, const guest_input_pointer_move *event);
bool input_emit_button(ev_out *out, const guest_input_button *event);
bool input_emit_key(ev_out *out, const guest_input_key *event);
bool input_emit_blob_key(ev_out *out, const guest_input_blob_key *event);
bool input_emit_guest_input_refused(ev_out *out, const guest_input_refused *event);
bool input_emit_input_done(ev_out *out, const guest_input_done *event);
uint16_t input_detail_u16(uint32_t value);

bool input_is_refused_chord(uint16_t key_code, uint8_t modifiers);
bool input_decode_utf8(const uint8_t *bytes, uint32_t length, uint32_t *consumed, uint32_t *code_point);
bool input_text_valid(const uint8_t *bytes, uint32_t length);
bool input_ascii_key(uint32_t code_point, uint16_t *key_code, bool *shift);
input_problem input_key_wanted_problem(const guest_input_key_wanted *event);
void input_fill_key_chord(const guest_input_key_wanted *event, input_key_step *queue, uint32_t *count);
void input_fill_codepoint(uint32_t code_point, input_key_step *queue, uint32_t *count);

uint64_t input_mix(uint64_t value);
uint64_t input_advance_rng(uint64_t rng_state);
uint32_t input_delay_in(uint64_t rng_state, uint32_t low_us, uint32_t high_us);
uint64_t input_effective_rng(const input_state *state);
uint64_t input_effective_next_req(const input_state *state);
void input_plan_move(const input_state *state, uint32_t pos_x, uint32_t pos_y, input_click_plan *plan);
void input_plan_click(const input_state *state, const guest_input_click_wanted *event, input_click_plan *plan);
void input_point_at(const input_state *state, const input_click_plan *plan, uint32_t step_num, uint32_t *out_pair);

int64_t input_floor_day(int64_t time_us);
bool input_day_advances(const input_state *state, int64_t time_us, int64_t *new_day);
void input_apply_day(input_state *state, int64_t time_us);
uint32_t input_site_submits(const input_state *state, uint16_t site_id, bool *full_new);
void input_record_submit(input_state *state, uint16_t site_id);

input_problem input_cap_problem(const input_state *state, int64_t time_us, uint16_t site_id, uint8_t flags);
input_problem input_move_problem(const input_state *state, const ev_head *head, const guest_input_move_wanted *event);
input_problem input_click_problem(const input_state *state, const ev_head *head, const guest_input_click_wanted *event);
input_problem input_type_problem(const input_state *state, const ev_head *head, const uint8_t *tail, uint32_t len);
input_problem input_blob_type_problem(const input_state *state, const ev_head *head,
                                      const guest_input_blob_type_wanted *event);
input_problem input_key_problem(const input_state *state, const ev_head *head, const guest_input_key_wanted *event);
input_problem input_run_problem(const input_state *state, const ev_head *head);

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
void input_state_on_run_started(input_state *state, const ev_head *head, const guest_input_run_started *event);

#endif
