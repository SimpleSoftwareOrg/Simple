#ifndef SYSTEMS_DESK_WORK_VERIFY_TESTS_VERIFY_BENCH_H
#define SYSTEMS_DESK_WORK_VERIFY_TESTS_VERIFY_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/verify/verify.h"

enum {
    VB_FOREIGN_CLICK = WORK_GUEST_CLICK_WANTED,
    VB_FOREIGN_TYPE = WORK_GUEST_TYPE_WANTED,
    VB_FOREIGN_KEY = WORK_GUEST_KEY_WANTED,
    VB_FOREIGN_SCREEN_WANTED = WORK_GUEST_SCREEN_WANTED,
    VB_FOREIGN_SCREEN_FRAME = WORK_GUEST_SCREEN_FRAME,
    VB_FOREIGN_CONSOLE_LOCKED = WORK_GUEST_CONSOLE_LOCKED,
    VB_FOREIGN_CONSOLE_UNLOCKED = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    VB_FOREIGN_MOVE = WORK_GUEST_MOVE_WANTED,
    VB_FOREIGN_CLOCK_TICK = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
    VB_FOREIGN_CLOCK_WAKE = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 2
};

enum {
    VB_TRACE_MAX = 128,
    VB_REC_BYTES = 160
};

typedef struct vb_record {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    unsigned char bytes[VB_REC_BYTES];
} vb_record;

typedef struct vb_trace {
    uint32_t count;
    uint32_t reserved;
    vb_record items[VB_TRACE_MAX];
} vb_trace;

bool vb_open(void);
evtest_kit *vb_kit(void);
const verify_state *vb_state(void);
bool vb_preset(const verify_state *state);
void vb_fill(uint8_t *dest, uint32_t count, uint8_t seed);
void vb_make_step(work_step *step, uint8_t kind, uint8_t flags);

typedef struct vb_ask {
    uint32_t run_id;
    uint16_t step_index;
    uint8_t frame_seed;
    uint8_t qid;
} vb_ask;

evtest_rc vb_step_raw(uint16_t kind, const void *payload, uint32_t len);
evtest_rc vb_load_playbook(const work_step *steps, uint16_t count, uint16_t gate_step);
evtest_rc vb_load_readback(const work_step *steps, uint16_t count, uint16_t max_tries, uint16_t spacing);
evtest_rc vb_start_run(uint32_t run_id, uint8_t flags, uint8_t content_seed);
evtest_rc vb_typed(uint32_t run_id, uint16_t step_index, uint8_t content_seed);
evtest_rc vb_typed_fields(uint32_t run_id, uint16_t step_index, const uint8_t *fields, uint16_t count);
evtest_rc vb_preview(vb_ask ask, const uint8_t *fields, uint16_t count);
evtest_rc vb_answer(vb_ask ask, uint8_t code);
evtest_rc vb_replied(vb_ask ask, uint8_t qkind, uint8_t code);
evtest_rc vb_step_started(uint32_t run_id, uint16_t step_index, uint8_t phase);
evtest_rc vb_step_ended(uint32_t run_id, uint16_t step_index, uint8_t result);
evtest_rc vb_run_ended(uint32_t run_id, uint8_t result, uint8_t next_action);
evtest_rc vb_tick(uint32_t count);
evtest_rc vb_clock_tick(uint32_t at_s, uint32_t missed);
evtest_rc vb_verify_timeout_set(uint32_t timeout_ticks);
evtest_rc vb_rb_wait_set(uint32_t wait_ticks);
evtest_rc vb_frame(uint8_t seed, uint32_t step_num);
evtest_rc vb_address(uint32_t run_id, uint16_t step_index, const char *url);
evtest_rc vb_lock(void);
evtest_rc vb_unlock(void);
evtest_rc vb_restart(void);

uint32_t vb_outputs(void);
uint16_t vb_out_kind(uint32_t index);
const unsigned char *vb_out_payload(uint32_t index);
uint32_t vb_out_len(uint32_t index);
bool vb_has_kind(uint16_t kind);
bool vb_out_gate_refused(uint8_t reason);
bool vb_out_gate_result(uint8_t result, uint8_t sub_reason, uint8_t frame_seed);
bool vb_out_preview_ended(uint8_t passed, uint8_t stop_reason, uint8_t field_code);
bool vb_out_rb_ended(uint8_t result, uint8_t next_action, uint8_t stop_reason, uint16_t tries);
void vb_record_outputs(vb_trace *trace);
bool vb_any_submit_emitted(void);

#endif
