#ifndef SYSTEMS_DESK_GUEST_SCREEN_SRC_SCREEN_GLUE_H
#define SYSTEMS_DESK_GUEST_SCREEN_SRC_SCREEN_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "systems/desk/guest/screen/screen.h"

typedef struct screen_problem {
    uint16_t reason;
    uint16_t detail;
} screen_problem;

__attribute__((warn_unused_result)) const screen_state *screen_read_state(const ev_view *view);

__attribute__((warn_unused_result)) bool screen_emit_frame(ev_out *out, const guest_screen_frame *event);
__attribute__((warn_unused_result)) bool screen_emit_guest_screen_refused(ev_out *out, const guest_screen_refused *event);
__attribute__((warn_unused_result)) bool screen_emit_driver_wanted(ev_out *out, const guest_screen_wanted *event);

__attribute__((warn_unused_result)) bool screen_size_valid(uint32_t width, uint32_t height);
__attribute__((warn_unused_result)) uint16_t screen_detail_u16(uint32_t value);

void screen_on_wanted(const ev_view *view, const ev_head *head, const guest_screen_wanted *event, ev_out *out);
void screen_on_captured(const ev_view *view, const ev_head *head, const guest_screen_captured *event, ev_out *out);
void screen_on_failed(const ev_view *view, const ev_head *head, const guest_screen_failed *event, ev_out *out);
void screen_on_size_set(const ev_view *view, const ev_head *head, const guest_screen_size_set *event, ev_out *out);

void screen_state_on_wanted(screen_state *state, const ev_head *head, const guest_screen_wanted *event);
void screen_state_on_captured(screen_state *state, const ev_head *head, const guest_screen_captured *event);
void screen_state_on_failed(screen_state *state, const ev_head *head, const guest_screen_failed *event);
void screen_state_on_frame(screen_state *state, const ev_head *head, const guest_screen_frame *event);
void screen_state_on_size_set(screen_state *state, const ev_head *head, const guest_screen_size_set *event);
void screen_state_on_console_locked(screen_state *state, const ev_head *head, const guest_console_locked *event);
void screen_state_on_console_unlocked(screen_state *state, const ev_head *head, const guest_console_unlocked *event);
void screen_state_on_started(screen_state *state, const ev_head *head, const ev_started *event);
void screen_state_on_run_started(screen_state *state, const ev_head *head, const guest_input_run_started *event);

#endif
