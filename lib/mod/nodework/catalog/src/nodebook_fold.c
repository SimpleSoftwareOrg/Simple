#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/nodework/catalog/nodebook_book.h"

static nodebook_job *job_row(nodebook_state *state, uint64_t number) {
    const nodebook_job *job = nodebook_find_job(state, number);
    return job == NULL ? NULL : &state->jobs[job - state->jobs];
}

static nodebook_try *open_row(nodebook_state *state, const nodework_key *key) {
    const nodebook_try *row = nodebook_find_try(state, key);
    return row == NULL || !nodebook_try_open(row) ? NULL : &state->tries[row - state->tries];
}

static bool has_try(const nodebook_state *state, uint64_t job) {
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) {
        const nodebook_try *row = &state->tries[index];
        if (row->phase != NODEBOOK_FREE && row->job == job) return true;
    }
    return false;
}

static void free_job_if_done(nodebook_state *state, uint64_t number) {
    nodebook_job *job = job_row(state, number);
    if (job == NULL || job->phase != NODEBOOK_JOB_FINISHED || has_try(state, number)) return;
    memset(job, 0, sizeof *job);
}

static void free_try(nodebook_state *state, nodebook_try *row) {
    uint64_t job = row->job;
    memset(row, 0, sizeof *row);
    free_job_if_done(state, job);
}

static void close_for_job(nodebook_state *state, uint64_t number, bool is_result) {
    nodebook_job *job = job_row(state, number);
    if (job == NULL || job->phase != NODEBOOK_JOB_OPEN) return;
    if (!is_result) job->failures++;
    if (is_result || job->failures >= NODEBOOK_FAILURES_MOST) job->phase = NODEBOOK_JOB_FINISHED;
}

void nodebook_book_on_job_wanted(nodebook_state *state, const ev_head *head, const nodework_job_wanted *event) {
    nodebook_job job = {.number = head->seq, .demand = event->demand, .wall_limit_ms = event->wall_limit_ms,
                        .processor_ms = event->processor_ms, .phase = NODEBOOK_JOB_OPEN,
                        .work_class = event->work_class};
    memcpy(job.spec_digest, event->spec_digest, sizeof job.spec_digest);
    for (uint32_t index = 0; index < NODEBOOK_JOBS; index++) {
        if (state->jobs[index].phase != NODEBOOK_JOB_FREE) continue;
        state->jobs[index] = job;
        return;
    }
}

void nodebook_book_on_placed(nodebook_state *state, const ev_head *head, const nodework_placed *event) {
    nodebook_try row = {.key = {.seq = head->seq, .cluster = event->cluster, .epoch = event->epoch},
                        .job = event->job, .node = event->node, .phase = NODEBOOK_ORDERED};
    const nodebook_job *job = nodebook_find_job(state, event->job);
    if (job == NULL || !nodebook_takes_placed(state, event)) return;
    memcpy(row.spec_digest, job->spec_digest, sizeof row.spec_digest);
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) {
        if (state->tries[index].phase != NODEBOOK_FREE) continue;
        state->tries[index] = row;
        return;
    }
}

void nodebook_book_on_want(nodebook_state *state, const ev_head *head, const nodework_want *event) {
    nodebook_try *row = open_row(state, &event->key);
    (void)head;
    if (event->verb != NODEWORK_STOP || row == NULL || row->node != event->node) return;
    row->phase = nodebook_never_started(row) ? NODEBOOK_STOPPING : NODEBOOK_STOPPING_STARTED;
}

static void see_try(nodebook_state *state, nodebook_try *row, ev_bytes list) {
    nodework_seen seen;
    bool listed = nodebook_find_seen(list, &row->key, &seen);
    nodebook_action action = nodebook_compare(row, listed ? &seen : NULL);
    if (action == NODEBOOK_START) row->phase = NODEBOOK_STARTED;
    if (action == NODEBOOK_START_AND_STOP) row->phase = NODEBOOK_STOPPING_STARTED;
    if (action == NODEBOOK_RELEASE) free_try(state, row);
}

void nodebook_book_on_report(nodebook_state *state, const ev_head *head, const nodework_report *event, ev_bytes tail) {
    nodebook_node node = {.size = event->size, .boot = event->boot, .starts = event->starts, .number = event->number,
                          .no_new_work = event->no_new_work};
    (void)head;
    if (!nodebook_takes_report(state, event)) return;
    node.health = state->nodes[event->node].health;
    state->nodes[event->node] = node;
    for (uint32_t index = 0; index < NODEBOOK_TRIES; index++) {
        nodebook_try *row = &state->tries[index];
        if (row->phase != NODEBOOK_FREE && row->node == event->node) see_try(state, row, tail);
    }
}

void nodebook_book_on_ended(nodebook_state *state, const ev_head *head, const nodework_ended *event) {
    nodebook_try *row = open_row(state, &event->key);
    (void)head;
    if (row == NULL) return;
    row->phase = NODEBOOK_CLOSED;
    close_for_job(state, row->job, event->is_result != 0);
}

void nodebook_book_on_not_started(nodebook_state *state, const ev_head *head, const nodework_not_started *event) {
    nodebook_try *row = open_row(state, &event->key);
    (void)head;
    if (row == NULL || !nodebook_never_started(row)) return;
    if (event->reason == NODEWORK_NO_ROOM && row->node < NODEBOOK_NODES) state->nodes[row->node].no_room = 1;
    close_for_job(state, row->job, false);
    row->phase = NODEBOOK_CLOSED;
    if (event->reason != NODEWORK_OTHER_WORK) free_try(state, row);
}

void nodebook_book_on_node_changed(nodebook_state *state, const ev_head *head, const nodework_node_changed *event) {
    (void)head;
    if (event->node < NODEBOOK_NODES) state->nodes[event->node].health = event->health;
}

void nodebook_book_on_started(nodebook_state *state, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    for (uint32_t index = 0; index < NODEBOOK_NODES; index++) state->nodes[index].health = NODEWORK_SUSPECT;
}
