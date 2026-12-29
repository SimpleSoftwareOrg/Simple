#ifndef SYSTEMS_DESK_WORK_RUN_RUN_H
#define SYSTEMS_DESK_WORK_RUN_RUN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/desk/work/run_plan/run_plan.h"
#include "systems/desk/work/run_rules/run_rules.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum {
    RUN_MAX_STEPS = WORK_STEPS_MAX
};

enum {
    RUN_STATE_IDLE = 0,
    RUN_STATE_RUNNING = 1,
    RUN_STATE_AT_GATE = 2,
    RUN_STATE_WAITING_PERSON = 3,
    RUN_STATE_DONE = 4,
    RUN_STATE_STOPPED = 5,
    RUN_STATE_UNKNOWN = 6,
    RUN_STATE_WAIT_READBACK = 7
};

typedef work_step run_step;


__attribute__((warn_unused_result)) bool run_load_playbook(run_state *state, const work_playbook_loaded *header, const run_step *steps,
                                                           uint32_t step_count);
__attribute__((warn_unused_result)) uint8_t run_step_modifiers(const run_state *state, uint16_t step_index);

__attribute__((warn_unused_result)) bool run_is_active(const run_state *state);
__attribute__((warn_unused_result)) uint32_t run_active_id(const run_state *state);
__attribute__((warn_unused_result)) uint16_t run_current_step(const run_state *state);
__attribute__((warn_unused_result)) uint8_t run_current_phase(const run_state *state);
__attribute__((warn_unused_result)) uint8_t run_current_state(const run_state *state);
__attribute__((warn_unused_result)) uint8_t run_last_result(const run_state *state);
__attribute__((warn_unused_result)) uint8_t run_last_stop_reason(const run_state *state);
__attribute__((warn_unused_result)) uint16_t run_last_stop_detail(const run_state *state);
__attribute__((warn_unused_result)) uint8_t run_last_next_action(const run_state *state);
__attribute__((warn_unused_result)) bool run_waiting_readback(const run_state *state);
__attribute__((warn_unused_result)) uint32_t run_readback_wait_limit(const run_state *state);
__attribute__((warn_unused_result)) uint32_t run_verify_timeout_limit(const run_state *state);
__attribute__((warn_unused_result)) uint32_t run_verify_wait_ticks(const run_state *state);
__attribute__((warn_unused_result)) bool run_monitor_is_down(const run_state *state);
__attribute__((warn_unused_result)) bool run_input_is_done(const run_state *state);
__attribute__((warn_unused_result)) bool run_gate_is_open(const run_state *state);
__attribute__((warn_unused_result)) bool run_console_is_locked(const run_state *state);
__attribute__((warn_unused_result)) uint32_t run_step_attempts(const run_state *state);
__attribute__((warn_unused_result)) uint32_t run_steps_taken(const run_state *state);
__attribute__((warn_unused_result)) uint32_t run_step_wait_ticks(const run_state *state);
__attribute__((warn_unused_result)) uint32_t run_total_wait_ticks(const run_state *state);

extern const ev_module run_module;

#endif
