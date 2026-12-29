#ifndef SYSTEMS_DESK_WORK_EVIDENCE_SRC_EVIDENCE_INTERNAL_H
#define SYSTEMS_DESK_WORK_EVIDENCE_SRC_EVIDENCE_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/evidence/evidence.h"

enum {
    EVIDENCE_SLOT_SCREEN_FRAME = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    EVIDENCE_SLOT_CLOCK_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    EVIDENCE_SLOT_CLOCK_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    EVIDENCE_USEC_PER_SEC = 1000000
};

__attribute__((warn_unused_result)) const evidence_state *evidence_read_state(const ev_view *view);
__attribute__((warn_unused_result)) bool evidence_emit_frame_removed(ev_out *out, const work_frame_removed *event);

__attribute__((warn_unused_result)) uint64_t evidence_add_u64_sat(uint64_t base, uint64_t delta);
__attribute__((warn_unused_result)) uint32_t evidence_add_u32_sat(uint32_t base, uint32_t delta);
__attribute__((warn_unused_result)) bool evidence_is_older(int64_t now_us, int64_t captured_us, uint32_t span_s);
__attribute__((warn_unused_result)) bool evidence_valid_class(uint8_t retention_class);
__attribute__((warn_unused_result)) uint32_t evidence_effective_short_span(const evidence_state *state);
__attribute__((warn_unused_result)) uint32_t evidence_effective_keep_span(const evidence_state *state);

__attribute__((warn_unused_result)) evidence_playbook *evidence_find_playbook(evidence_state *state, const uint8_t hash[WORK_HASH_BYTES]);
__attribute__((warn_unused_result)) const evidence_playbook *evidence_find_playbook_const(const evidence_state *state, const uint8_t hash[WORK_HASH_BYTES]);
__attribute__((warn_unused_result)) evidence_playbook *evidence_alloc_playbook(evidence_state *state, const uint8_t hash[WORK_HASH_BYTES]);

__attribute__((warn_unused_result)) evidence_run *evidence_find_run(evidence_state *state, uint32_t run_id);
__attribute__((warn_unused_result)) const evidence_run *evidence_find_run_const(const evidence_state *state, uint32_t run_id);
__attribute__((warn_unused_result)) bool evidence_evict_one_run(evidence_state *state, bool need_frame, bool need_exchange);
__attribute__((warn_unused_result)) evidence_run *evidence_alloc_run(evidence_state *state, uint32_t run_id);
__attribute__((warn_unused_result)) evidence_frame *evidence_alloc_frame(evidence_state *state);
__attribute__((warn_unused_result)) evidence_exchange *evidence_alloc_exchange(evidence_state *state, const evidence_run *target);
void evidence_touch_run_seq(evidence_run *run, uint64_t seq);

void evidence_on_tick(const ev_view *view, const ev_head *head, const work_tick *event, ev_out *out);
void evidence_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);

void evidence_state_on_playbook(evidence_state *state, const ev_head *head,
                                const work_playbook_loaded *event, ev_bytes tail);
void evidence_state_on_step_classes(evidence_state *state, const ev_head *head,
                                    const work_step_classes_set *event, ev_bytes tail);
void evidence_state_on_retention(evidence_state *state, const ev_head *head, const work_retention_set *event);
void evidence_state_on_run_started(evidence_state *state, const ev_head *head, const work_run_started *event);
void evidence_state_on_step_started(evidence_state *state, const ev_head *head, const work_step_started *event);
void evidence_state_on_step_ended(evidence_state *state, const ev_head *head, const work_step_ended *event);
void evidence_state_on_verify_asked(evidence_state *state, const ev_head *head, const work_verify_asked *event);
void evidence_state_on_verify_answered(evidence_state *state, const ev_head *head, const work_verify_answered *event);
void evidence_state_on_verify_replied(evidence_state *state, const ev_head *head, const work_verify_replied *event);
void evidence_state_on_verify_usage(evidence_state *state, const ev_head *head, const work_verify_usage *event);
void evidence_state_on_readback_started(evidence_state *state, const ev_head *head,
                                        const work_readback_started *event);
void evidence_state_on_readback_ended(evidence_state *state, const ev_head *head, const work_readback_ended *event);
void evidence_state_on_run_ended(evidence_state *state, const ev_head *head, const work_run_ended *event);
void evidence_state_on_frame_removed(evidence_state *state, const ev_head *head, const work_frame_removed *event);
void evidence_state_on_tick(evidence_state *state, const ev_head *head, const work_tick *event);
void evidence_state_on_clock_tick(evidence_state *state, const ev_head *head, const clock_tick *event);
void evidence_state_on_clock_wake(evidence_state *state, const ev_head *head, const clock_wake *event);
void evidence_state_on_screen_frame(evidence_state *state, const ev_head *head, const guest_screen_frame *event);

#endif
