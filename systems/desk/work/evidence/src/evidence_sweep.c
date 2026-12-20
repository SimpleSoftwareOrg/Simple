#include <string.h>

#include "systems/desk/work/evidence/src/evidence_internal.h"

static bool evidence_frame_expired(const evidence_state *state, const evidence_frame *frame, int64_t now_us) {
    uint32_t span_s;
    if (frame->used == 0u || frame->removed != 0u) return false;
    if (frame->retention_class == WORK_RETENTION_SHORT) span_s = evidence_effective_short_span(state);
    else if (frame->retention_class == WORK_RETENTION_KEEP) span_s = evidence_effective_keep_span(state);
    else return false;
    return evidence_is_older(now_us, frame->captured_time_us, span_s);
}

static bool evidence_has_unremoved_frame(const evidence_state *state) {
    for (uint32_t index = 0u; index < EVIDENCE_MAX_FRAMES; index++) {
        if (state->frames[index].used != 0u && state->frames[index].removed == 0u) return true;
    }
    return false;
}

static uint32_t evidence_sweep(const evidence_state *state, int64_t now_us, ev_out *out) {
    uint32_t emitted = 0u;
    for (uint32_t index = 0u; index < EVIDENCE_MAX_FRAMES && emitted < EVIDENCE_MAX_SWEEP_PER_TICK; index++) {
        const evidence_frame *frame = &state->frames[index];
        work_frame_removed removed = {0};
        if (!evidence_frame_expired(state, frame, now_us)) continue;
        memcpy(removed.frame_hash, frame->frame_hash, WORK_HASH_BYTES);
        removed.removed_time_us = now_us;
        removed.run_id = frame->run_id;
        removed.step_index = frame->step_index;
        removed.retention_class = frame->retention_class;
        if (!evidence_emit_frame_removed(out, &removed)) return emitted;
        emitted += 1u;
    }
    return emitted;
}

void evidence_on_tick(const ev_view *view, const ev_head *head, const work_tick *event, ev_out *out) {
    const evidence_state *state = evidence_read_state(view);
    (void)event;
    if (state == NULL) return;
    (void)evidence_sweep(state, head->time_us, out);
}

void evidence_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const evidence_state *state = evidence_read_state(view);
    clockwake_need need = {.seconds = CLOCKWAKE_DATA_MAX_S, .data_time = true};
    if (state == NULL) return;
    (void)evidence_sweep(state, head->time_us, out);
    if (evidence_has_unremoved_frame(state)) {
        (void)clockwake_after_tick(out, EVIDENCE_SLOT_CLOCK_WAKE, need, event);
    }
}

void evidence_state_on_clock_tick(evidence_state *state, const ev_head *head, const clock_tick *event) {
    (void)event;
    state->wake_s = 0u;
    state->last_tick_time_us = head->time_us;
    state->has_tick_time = 1u;
}

void evidence_state_on_clock_wake(evidence_state *state, const ev_head *head, const clock_wake *event) {
    (void)head;
    state->wake_s = clockwake_fold(state->wake_s, event);
}
