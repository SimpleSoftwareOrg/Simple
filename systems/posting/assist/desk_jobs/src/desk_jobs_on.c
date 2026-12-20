#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/assist/desk_jobs/src/desk_jobs_internal.h"

void desk_jobs_on_pub_due(const ev_view *view, const ev_head *head, const editorial_pub_due *event, ev_out *out) {
    const desk_jobs_state *state = desk_jobs_read_state(view);
    clockwake_need need = {.seconds = 1u, .data_time = false};
    (void)head;
    if (state == NULL || event->mode != EDITORIAL_MODE_DESK) return;
    (void)clockwake_after_step(out, ASSIST_CLOCK_WAKE, need, state->wake_s);
}

static uint32_t find_pending_due(const desk_jobs_state *state) {
    for (uint32_t idx = 0; idx < DESK_JOBS_PENDING_CAP; idx++) {
        if (state->pending_used[idx] != 0) return idx;
    }
    return DESK_JOBS_PENDING_CAP;
}

static void emit_desk_outcome(ev_out *out, const desk_jobs_outcome *outcome) {
    for (uint8_t idx = 0; idx < outcome->emit_count && idx < DESK_EMIT_MAX; idx++) {
        if (outcome->emits[idx].kind == ASSIST_JOB_OPENED && outcome->emits[idx].len == sizeof(assist_job_opened)) {
            assist_job_opened opened;
            memcpy(&opened, outcome->emits[idx].payload, sizeof opened);
            (void)desk_jobs_emit_opened(out, &opened);
        } else if (outcome->emits[idx].kind == ASSIST_REJECTED && outcome->emits[idx].len == sizeof(assist_rejected)) {
            assist_rejected rejected;
            memcpy(&rejected, outcome->emits[idx].payload, sizeof rejected);
            (void)desk_jobs_emit_rejected(out, &rejected);
        }
    }
}

static void reject_pending_due(ev_out *out, const uint8_t pub_id[ASSIST_ID_BYTES], uint8_t reason) {
    assist_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    memcpy(rejected.subject, pub_id, ASSIST_ID_BYTES);
    rejected.reason = reason;
    (void)desk_jobs_emit_rejected(out, &rejected);
}

static void open_pending_due(const posting_content_state *content, const desk_jobs_state *state, uint32_t idx,
                             ev_out *out) {
    uint32_t room_bytes = 0;
    desk_jobs_outcome *outcome = ev_scratch(out, &room_bytes);
    desk_open_req req;
    if (outcome == NULL || room_bytes < sizeof *outcome) return;
    memset(&req, 0, sizeof req);
    req.due = state->pending_due[idx];
    if (!posting_content_post_hash(content, req.due.post_id, req.due.revision, req.approval_hash)) {
        reject_pending_due(out, req.due.pub_id, ASSIST_REJECTED_NOT_FOUND);
        return;
    }
    (void)desk_jobs_open(state, &req, outcome);
    if (outcome->emit_count == 0) {
        reject_pending_due(out, req.due.pub_id, ASSIST_REJECTED_BAD_STATE);
        return;
    }
    emit_desk_outcome(out, outcome);
}

void desk_jobs_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const posting_content_state *content = desk_jobs_read_content(view);
    const desk_jobs_state *state = desk_jobs_read_state(view);
    uint32_t idx = state != NULL ? find_pending_due(state) : DESK_JOBS_PENDING_CAP;
    clockwake_need need = {.seconds = 0, .data_time = false};
    (void)head;
    if (content == NULL || state == NULL) return;
    if (idx < DESK_JOBS_PENDING_CAP) {
        open_pending_due(content, state, idx, out);
        if (state->pending_count > 1u) need.seconds = 1u;
    }
    (void)clockwake_after_tick(out, ASSIST_CLOCK_WAKE, need, event);
}
