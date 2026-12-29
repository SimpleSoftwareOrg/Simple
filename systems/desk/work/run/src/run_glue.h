#ifndef SYSTEMS_DESK_WORK_RUN_SRC_RUN_GLUE_H
#define SYSTEMS_DESK_WORK_RUN_SRC_RUN_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/run/run.h"
#include "systems/desk/work/run_plan/run_plan.h"

enum {
    RUN_SLOT_INPUT_CLICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    RUN_SLOT_INPUT_TYPE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    RUN_SLOT_INPUT_KEY = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    RUN_SLOT_SCREEN_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    RUN_SLOT_INPUT_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    RUN_SLOT_SCREEN_FRAME = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    RUN_SLOT_SCREEN_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    RUN_SLOT_CONSOLE_LOCKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    RUN_SLOT_CONSOLE_UNLOCKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8,
    RUN_SLOT_INPUT_MOVE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 9,
    RUN_SLOT_INPUT_DONE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 10,
    RUN_SLOT_MONITOR_DOWN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 11,
    RUN_SLOT_VM_EVENT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 12,
    RUN_SLOT_MONITOR_UP = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 13,
    RUN_SLOT_CLOCK_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 14,
    RUN_SLOT_CLOCK_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 15,
    RUN_SLOT_INPUT_BLOB_TYPE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 16
};

enum {
    RUN_IDX_INPUT_CLICK = 0,
    RUN_IDX_INPUT_TYPE = 1,
    RUN_IDX_INPUT_KEY = 2,
    RUN_IDX_SCREEN_WANTED = 3
};

typedef run_plan_stop run_stop_spec;

__attribute__((warn_unused_result)) const run_state *run_read_state(const ev_view *view);

__attribute__((warn_unused_result)) bool run_emit_work_run_started(ev_out *out, const work_run_started *event);
__attribute__((warn_unused_result)) bool run_emit_work_step_started(ev_out *out, const work_step_started *event);
__attribute__((warn_unused_result)) bool run_emit_work_step_ended(ev_out *out, const work_step_ended *event);
__attribute__((warn_unused_result)) bool run_emit_work_verify_asked(ev_out *out, const work_verify_asked *event);
__attribute__((warn_unused_result)) bool run_emit_work_typed_content(ev_out *out, const work_typed_content *event);
__attribute__((warn_unused_result)) unsigned char *run_emit_work_typed_fields(ev_out *out, const work_typed_fields *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_emit_work_run_stop_detail(ev_out *out, const work_run_stop_detail *event);
__attribute__((warn_unused_result)) bool run_emit_work_run_ended(ev_out *out, const work_run_ended *event);
__attribute__((warn_unused_result)) bool run_emit_work_rejected(ev_out *out, const work_rejected *event);
__attribute__((warn_unused_result)) bool run_emit_guest_input_move_wanted(ev_out *out, const guest_input_move_wanted *event);
__attribute__((warn_unused_result)) bool run_emit_guest_input_click_wanted(ev_out *out, const guest_input_click_wanted *event);
__attribute__((warn_unused_result)) unsigned char *run_emit_guest_input_type_wanted(ev_out *out, const work_guest_type_wanted *event,
                                                                                    uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool run_emit_guest_input_blob_type_wanted(ev_out *out, const work_guest_blob_type_wanted *event);
__attribute__((warn_unused_result)) bool run_emit_guest_input_key_wanted(ev_out *out, const guest_input_key_wanted *event);
__attribute__((warn_unused_result)) bool run_emit_guest_screen_wanted(ev_out *out, const guest_screen_wanted *event);
void run_wake_after_step(const run_state *state, ev_out *out);
void run_stop_monitor_down_start(const work_run_started *started, ev_out *out);
void run_on_input_done(const ev_view *view, const ev_head *head, const work_guest_input_done *event, ev_out *out);
void run_on_monitor_down(const ev_view *view, const ev_head *head, const work_guest_monitor_down *event, ev_out *out);
void run_on_vm_event(const ev_view *view, const ev_head *head, const work_guest_vm_event *event, ev_out *out);
void run_on_verify_timeout_set(const ev_view *view, const ev_head *head, const work_verify_timeout_set *event,
                               ev_out *out);
void run_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void run_state_on_input_done(run_state *state, const ev_head *head, const work_guest_input_done *event);
void run_state_on_monitor_down(run_state *state, const ev_head *head, const work_guest_monitor_down *event);
void run_state_on_monitor_up(run_state *state, const ev_head *head, const guest_monitor_up *event);
void run_state_on_verify_timeout_set(run_state *state, const ev_head *head, const work_verify_timeout_set *event);
void run_state_on_clock_tick(run_state *state, const ev_head *head, const clock_tick *event);
void run_state_on_clock_wake(run_state *state, const ev_head *head, const clock_wake *event);
void run_state_on_started(run_state *state, const ev_head *head, const ev_started *event);


typedef run_plan_stop_ctx run_stop_ctx;

__attribute__((warn_unused_result)) bool run_is_page_run(const run_state *state, uint32_t run_id);
void run_page_ended(run_state *state, const work_run_ended *event);
void run_state_on_page_plan(run_state *state, const ev_head *head, const work_page_plan_loaded *event, ev_bytes tail);
void run_state_on_page_started(run_state *state, const ev_head *head, const work_page_run_started *event);
void run_state_on_page_releases(run_state *state, const ev_head *head, const work_page_release_wanted *event);
void run_state_on_page_moved(run_state *state, const ev_head *head, const work_page_moved *event);
void run_state_on_site_cleared(run_state *state, const ev_head *head, const work_site_cleared *event);
void run_emit_stop(const run_state *state, ev_out *out, uint16_t step_index, run_stop_spec spec);
void run_emit_stop_ctx(const run_stop_ctx *ctx, ev_out *out, uint16_t step_index, run_stop_spec spec);
void run_emit_reject(ev_out *out, uint32_t run_id, uint16_t reason, uint16_t detail);
__attribute__((warn_unused_result)) bool run_emit_step_input(const run_state *state, const run_stop_ctx *ctx, uint16_t step_index, ev_out *out);
__attribute__((warn_unused_result)) bool run_emit_input_for_step(const run_state *state, uint16_t step_index, ev_out *out);
__attribute__((warn_unused_result)) bool run_emit_capture_for_step(uint16_t step_index, ev_out *out);
__attribute__((warn_unused_result)) bool run_emit_typed_for_preview(const run_state *state, ev_out *out);
void run_advance_to_step(const run_state *state, uint16_t step_index, ev_out *out);
void run_start_step_after_wanted(const run_state *state, const work_run_started *started, ev_out *out);
void run_retry_step(const run_state *state, uint32_t attempt, ev_out *out);

void run_on_playbook(const ev_view *view, const ev_head *head, const work_playbook_loaded *event, ev_out *out);
void run_on_playbook_mods(const ev_view *view, const ev_head *head, const work_playbook_mods_set *event, ev_out *out);
void run_on_start_allowed(const ev_view *view, const ev_head *head, const work_site_start_allowed *event, ev_out *out);
void run_on_run_wanted(const ev_view *view, const ev_head *head, const work_run_wanted *event, ev_out *out);
void run_on_tick(const ev_view *view, const ev_head *head, const work_tick *event, ev_out *out);
void run_on_screen_frame(const ev_view *view, const ev_head *head, const work_guest_screen_frame *event, ev_out *out);
void run_on_verify_answered(const ev_view *view, const ev_head *head, const work_verify_answered *event, ev_out *out);
void run_on_verify_replied(const ev_view *view, const ev_head *head, const work_verify_replied *event, ev_out *out);
void run_on_preview_ended(const ev_view *view, const ev_head *head, const work_preview_ended *event, ev_out *out);
void run_on_readback_ended(const ev_view *view, const ev_head *head, const work_readback_ended *event, ev_out *out);
void run_on_console_locked(const ev_view *view, const ev_head *head, const work_guest_console_locked *event, ev_out *out);
void run_on_input_refused(const ev_view *view, const ev_head *head, const work_guest_input_refused *event, ev_out *out);
void run_on_screen_refused(const ev_view *view, const ev_head *head, const work_guest_screen_refused *event, ev_out *out);
void run_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void run_on_rb_wait_set(const ev_view *view, const ev_head *head, const work_readback_wait_set *event, ev_out *out);
void run_on_stop_wanted(const ev_view *view, const ev_head *head, const work_run_stop_wanted *event, ev_out *out);

void run_state_on_playbook(run_state *state, const ev_head *head, const work_playbook_loaded *event, ev_bytes tail);
void run_state_on_playbook_mods(run_state *state, const ev_head *head, const work_playbook_mods_set *event, ev_bytes tail);
void run_state_on_run_started(run_state *state, const ev_head *head, const work_run_started *event);
void run_state_on_step_started(run_state *state, const ev_head *head, const work_step_started *event);
void run_state_on_step_ended(run_state *state, const ev_head *head, const work_step_ended *event);
void run_state_on_verify_asked(run_state *state, const ev_head *head, const work_verify_asked *event);
void run_state_on_verify_answered(run_state *state, const ev_head *head, const work_verify_answered *event);
void run_state_on_verify_replied(run_state *state, const ev_head *head, const work_verify_replied *event);
void run_state_on_run_stop_detail(run_state *state, const ev_head *head, const work_run_stop_detail *event);
void run_state_on_gate_opened(run_state *state, const ev_head *head, const work_gate_opened *event);
void run_state_on_gate_refused(run_state *state, const ev_head *head, const work_gate_refused *event);
void run_state_on_run_ended(run_state *state, const ev_head *head, const work_run_ended *event);
void run_state_on_tick(run_state *state, const ev_head *head, const work_tick *event);
void run_state_on_screen_frame(run_state *state, const ev_head *head, const work_guest_screen_frame *event);
void run_state_on_console_locked(run_state *state, const ev_head *head, const work_guest_console_locked *event);
void run_state_on_console_unlocked(run_state *state, const ev_head *head, const guest_console_unlocked *event);
void run_state_on_rb_wait_set(run_state *state, const ev_head *head, const work_readback_wait_set *event);
void run_state_on_content_bound(run_state *state, const ev_head *head, const work_content_bound *event, ev_bytes tail);
void run_state_on_content_failed(run_state *state, const ev_head *head, const work_content_failed *event);
void run_state_on_media_dir_set(run_state *state, const ev_head *head, const work_media_dir_set *event, ev_bytes tail);

#endif
