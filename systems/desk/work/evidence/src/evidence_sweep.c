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

void evidence_on_tick(const ev_view *view, const ev_head *head, const work_tick *event, ev_out *out) {
    const evidence_state *state = evidence_read_state(view);
    uint32_t emitted = 0;
    (void)event;
    if (state == NULL) return;
    for (uint32_t index = 0; index < EVIDENCE_MAX_FRAMES && emitted < EVIDENCE_MAX_SWEEP_PER_TICK; index++) {
        const evidence_frame *frame = &state->frames[index];
        work_frame_removed removed = {0};
        if (!evidence_frame_expired(state, frame, head->time_us)) continue;
        memcpy(removed.frame_hash, frame->frame_hash, WORK_HASH_BYTES);
        removed.removed_time_us = head->time_us;
        removed.run_id = frame->run_id;
        removed.step_index = frame->step_index;
        removed.retention_class = frame->retention_class;
        if (!evidence_emit_frame_removed(out, &removed)) return;
        emitted += 1u;
    }
}
