#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/nodework/nodebook/src/nodebook_glue.h"

static void look(ev_out *out) {
    nodework_look event = {0};
    (void)nodebook_emit_look(out, &event);
}

static void order(const nodebook_try *row, uint8_t verb, ev_out *out) {
    nodework_want want = {.key = row->key, .node = row->node, .verb = verb};
    (void)nodebook_emit_want(out, &want);
}

static void order_run(const nodebook_state *state, const nodebook_try *row, ev_out *out) {
    const nodebook_job *job = nodebook_find_job(state, row->job);
    nodework_want want = {.key = row->key, .job = row->job, .node = row->node, .verb = NODEWORK_RUN};
    if (job == NULL) return;
    want.demand = job->demand;
    want.wall_limit_ms = job->wall_limit_ms;
    memcpy(want.spec_digest, job->spec_digest, sizeof want.spec_digest);
    (void)nodebook_emit_want(out, &want);
}

static void store_end(const nodebook_state *state, const nodebook_try *row, const nodework_seen *seen, ev_out *out) {
    const nodebook_job *job = nodebook_find_job(state, row->job);
    nodework_ended ended = {.key = row->key, .job = row->job, .code = seen->code, .cpu_ms = seen->cpu_ms,
                            .peak_kib = seen->peak_kib, .cause = seen->cause};
    bool unfinished = job != NULL && job->phase == NODEBOOK_JOB_OPEN;
    ended.is_result = unfinished && nodebook_cause_is_result(seen->cause);
    memcpy(ended.result_digest, seen->result_digest, sizeof ended.result_digest);
    if (nodebook_emit_ended(out, &ended)) order(row, NODEWORK_FORGET, out);
}

static void store_lost(const nodebook_try *row, ev_out *out) {
    nodework_ended ended = {.key = row->key, .job = row->job, .cause = NODEWORK_CAUSE_LOST};
    (void)nodebook_emit_ended(out, &ended);
}

static void store_not_started(const nodebook_try *row, uint8_t reason, ev_out *out) {
    nodework_not_started closed = {.key = row->key, .job = row->job, .reason = reason};
    (void)nodebook_emit_not_started(out, &closed);
}

static void answer(const nodebook_state *state, const nodebook_try *row, const nodework_seen *seen, ev_out *out) {
    nodebook_action action = nodebook_compare(row, seen);
    if (action == NODEBOOK_RUN) order_run(state, row, out);
    if (action == NODEBOOK_STOP || action == NODEBOOK_START_AND_STOP) order(row, NODEWORK_STOP, out);
    if (action == NODEBOOK_STORE) store_end(state, row, seen, out);
    if (action == NODEBOOK_LOSE) store_lost(row, out);
    if (action == NODEBOOK_REFUSE) store_not_started(row, NODEWORK_OTHER_WORK, out);
    if (action == NODEBOOK_FORGET) order(row, NODEWORK_FORGET, out);
}

static void answer_rows(const nodebook_state *state, uint16_t node, ev_bytes list, ev_out *out) {
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) {
        const nodebook_try *row = &state->tries[index];
        nodework_seen seen;
        bool listed;
        if (row->phase == NODEBOOK_FREE || row->node != node) continue;
        listed = nodebook_find_seen(list, &row->key, &seen);
        answer(state, row, listed ? &seen : NULL, out);
    }
}

static void answer_strangers(const nodebook_state *state, uint16_t node, ev_bytes list, ev_out *out) {
    nodework_seen seen;
    for (size_t offset = 0; list.len - offset >= sizeof seen; offset += sizeof seen) {
        nodebook_try stranger = {.node = node, .phase = NODEBOOK_CLOSED};
        const nodebook_try *row;
        memcpy(&seen, list.bytes + offset, sizeof seen);
        row = nodebook_find_try(state, &seen.key);
        if (row != NULL && row->node == node) continue;
        stranger.key = seen.key;
        answer(state, &stranger, &seen, out);
    }
}

void nodebook_on_report(const ev_view *view, const ev_head *head, const nodework_report *event, ev_out *out) {
    const nodebook_state *state = nodebook_read_book(view);
    ev_bytes list = {0};
    (void)head;
    if (state == NULL) return;
    list.bytes = ev_view_tail(view, &list.len);
    if (nodebook_takes_report(state, event)) {
        answer_rows(state, event->node, list, out);
        answer_strangers(state, event->node, list, out);
    }
    look(out);
}

void nodebook_on_job_wanted(const ev_view *view, const ev_head *head, const nodework_job_wanted *event, ev_out *out) {
    const nodebook_state *state = nodebook_read_book(view);
    nodework_job_dropped dropped = {.job = head->seq, .reason = NODEWORK_BOOK_FULL};
    (void)event;
    if (state == NULL) return;
    if (!nodebook_has_job_room(state)) (void)nodebook_emit_job_dropped(out, &dropped);
    look(out);
}

void nodebook_on_placed(const ev_view *view, const ev_head *head, const nodework_placed *event, ev_out *out) {
    const nodebook_state *state = nodebook_read_book(view);
    nodebook_try row = {.key = {.seq = head->seq, .cluster = event->cluster, .epoch = event->epoch}, .job = event->job,
                        .node = event->node};
    if (state != NULL && nodebook_takes_placed(state, event)) order_run(state, &row, out);
}

void nodebook_on_refused(const ev_view *view, const ev_head *head, const nodework_refused *event, ev_out *out) {
    const nodebook_state *state = nodebook_read_book(view);
    const nodebook_try *row;
    (void)head;
    if (state == NULL) return;
    row = nodebook_find_try(state, &event->key);
    if (row != NULL && row->node == event->node && nodebook_never_started(row)) store_not_started(row, event->reason, out);
    look(out);
}

void nodebook_on_node_changed(const ev_view *view, const ev_head *head, const nodework_node_changed *event, ev_out *out) {
    (void)view;
    (void)head;
    (void)event;
    look(out);
}

void nodebook_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    (void)view;
    (void)head;
    (void)event;
    look(out);
}

static void settle_job(const ev_view *view, const nodework_key *key, bool is_result, ev_out *out) {
    const nodebook_state *state = nodebook_read_book(view);
    const nodebook_try *row = state == NULL ? NULL : nodebook_find_try(state, key);
    const nodebook_job *job = row == NULL || !nodebook_try_open(row) ? NULL : nodebook_find_job(state, row->job);
    nodework_job_dropped dropped = {.reason = NODEWORK_TOO_MANY_TRIES};
    if (job == NULL || job->phase != NODEBOOK_JOB_OPEN) return;
    if (!is_result && job->failures + 1 < NODEBOOK_FAILURES_MOST) return;
    dropped.job = job->number;
    if (!is_result) (void)nodebook_emit_job_dropped(out, &dropped);
    row = nodebook_open_try(state, job->number, key);
    if (row != NULL) order(row, NODEWORK_STOP, out);
}

void nodebook_on_ended(const ev_view *view, const ev_head *head, const nodework_ended *event, ev_out *out) {
    (void)head;
    settle_job(view, &event->key, event->is_result != 0, out);
}

void nodebook_on_not_started(const ev_view *view, const ev_head *head, const nodework_not_started *event, ev_out *out) {
    (void)head;
    settle_job(view, &event->key, false, out);
}
