#ifndef SYSTEMS_DESK_WORK_RUN_TESTS_RUN_BENCH_H
#define SYSTEMS_DESK_WORK_RUN_TESTS_RUN_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/run/run.h"

enum {
    RUN_BENCH_FOREIGN_CLICK = WORK_GUEST_CLICK_WANTED,
    RUN_BENCH_FOREIGN_TYPE = WORK_GUEST_TYPE_WANTED,
    RUN_BENCH_FOREIGN_KEY = WORK_GUEST_KEY_WANTED,
    RUN_BENCH_FOREIGN_SCREEN_WANTED = WORK_GUEST_SCREEN_WANTED,
    RUN_BENCH_FOREIGN_INPUT_REFUSED = WORK_GUEST_INPUT_REFUSED,
    RUN_BENCH_FOREIGN_SCREEN_FRAME = WORK_GUEST_SCREEN_FRAME,
    RUN_BENCH_FOREIGN_SCREEN_REFUSED = WORK_GUEST_SCREEN_REFUSED,
    RUN_BENCH_FOREIGN_CONSOLE_LOCKED = WORK_GUEST_CONSOLE_LOCKED,
    RUN_BENCH_FOREIGN_CONSOLE_UNLOCKED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    RUN_BENCH_FOREIGN_MOVE = WORK_GUEST_MOVE_WANTED,
    RUN_BENCH_FOREIGN_INPUT_DONE = WORK_GUEST_INPUT_DONE,
    RUN_BENCH_FOREIGN_MONITOR_DOWN = WORK_GUEST_MONITOR_DOWN,
    RUN_BENCH_FOREIGN_VM_EVENT = WORK_GUEST_VM_EVENT,
    RUN_BENCH_FOREIGN_MONITOR_UP = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
    RUN_BENCH_FOREIGN_CLOCK_TICK = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2,
    RUN_BENCH_FOREIGN_CLOCK_WAKE = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 3
};

enum {
    RUN_BENCH_TRACE_MAX = 128,
    RUN_BENCH_REC_BYTES = 128
};

typedef struct run_bench_record {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    unsigned char bytes[RUN_BENCH_REC_BYTES];
} run_bench_record;

typedef struct run_bench_trace {
    uint32_t count;
    uint32_t reserved;
    run_bench_record items[RUN_BENCH_TRACE_MAX];
} run_bench_trace;

__attribute__((warn_unused_result)) bool run_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *run_bench_kit(void);
__attribute__((warn_unused_result)) const run_state *run_bench_state(void);
__attribute__((warn_unused_result)) bool run_bench_preset(const run_state *state);

void run_bench_fill(uint8_t *dest, uint32_t count, uint8_t seed);
void run_bench_make_step(run_step *step, uint8_t kind, uint8_t flags, uint32_t cap_ticks);
void run_bench_set_hash(uint8_t seed);

__attribute__((warn_unused_result)) evtest_rc run_bench_step_raw(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) evtest_rc run_bench_load(const run_step *steps, uint16_t count, uint16_t gate_step, uint32_t budget);
__attribute__((warn_unused_result)) evtest_rc run_bench_load_capped(const run_step *steps, uint16_t count, uint32_t step_cap);
__attribute__((warn_unused_result)) evtest_rc run_bench_want(uint8_t flags, uint8_t hash_seed);
__attribute__((warn_unused_result)) evtest_rc run_bench_tick(uint32_t count);
__attribute__((warn_unused_result)) evtest_rc run_bench_clock_tick(uint32_t at_s, uint32_t missed);
__attribute__((warn_unused_result)) evtest_rc run_bench_input_done(uint64_t request_id);
__attribute__((warn_unused_result)) evtest_rc run_bench_monitor_down(uint64_t session_num, uint8_t reason);
__attribute__((warn_unused_result)) evtest_rc run_bench_monitor_up(uint64_t session_num);
__attribute__((warn_unused_result)) evtest_rc run_bench_vm_event(uint64_t session_num, uint8_t kind);
__attribute__((warn_unused_result)) evtest_rc run_bench_verify_timeout_set(uint32_t timeout_ticks);
__attribute__((warn_unused_result)) evtest_rc run_bench_frame(uint8_t seed, uint32_t step_num);
__attribute__((warn_unused_result)) evtest_rc run_bench_answer(uint8_t answer_code, uint32_t run_id, uint16_t step_index);
__attribute__((warn_unused_result)) evtest_rc run_bench_replied(uint8_t qkind, uint8_t answer_code, uint32_t run_id, uint16_t step_index);
__attribute__((warn_unused_result)) evtest_rc run_bench_preview_ended(uint32_t run_id, uint16_t step_index, uint8_t passed, uint8_t fields_checked);
__attribute__((warn_unused_result)) evtest_rc run_bench_readback_ended(uint32_t run_id, uint8_t result, uint8_t stop_reason, uint8_t next_action);
__attribute__((warn_unused_result)) evtest_rc run_bench_gate_open(uint32_t run_id, uint16_t step_index);
__attribute__((warn_unused_result)) evtest_rc run_bench_gate_refuse(uint32_t run_id, uint16_t step_index, uint8_t reason);
__attribute__((warn_unused_result)) evtest_rc run_bench_lock(void);
__attribute__((warn_unused_result)) evtest_rc run_bench_unlock(void);
__attribute__((warn_unused_result)) evtest_rc run_bench_input_refused(uint16_t reason);
__attribute__((warn_unused_result)) evtest_rc run_bench_driver_refused(uint16_t detail);
__attribute__((warn_unused_result)) evtest_rc run_bench_screen_refused(uint16_t reason);
__attribute__((warn_unused_result)) evtest_rc run_bench_restart(void);

__attribute__((warn_unused_result)) uint32_t run_bench_outputs(void);
__attribute__((warn_unused_result)) uint16_t run_bench_out_kind(uint32_t index);
__attribute__((warn_unused_result)) const unsigned char *run_bench_out_payload(uint32_t index);
__attribute__((warn_unused_result)) uint32_t run_bench_out_len(uint32_t index);
__attribute__((warn_unused_result)) bool run_bench_has_output_kind(uint16_t kind);
__attribute__((warn_unused_result)) bool run_bench_out_rejected(uint16_t reason);
__attribute__((warn_unused_result)) bool run_bench_out_ended(uint8_t result, uint8_t stop_reason, uint8_t next_action);
void run_bench_record_outputs(run_bench_trace *trace);
void run_bench_clear_journal_restart(void);

#endif
