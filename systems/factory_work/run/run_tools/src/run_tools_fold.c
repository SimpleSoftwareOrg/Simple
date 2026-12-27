#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_tools/src/run_tools_glue.h"

const run_tools_wait *run_tools_wait_of(const run_tools_waits *ring, uint64_t call_seq) {
    if (ring == NULL) return NULL;
    for (uint32_t index = 0; index < RUN_TOOLS_WAITS; index++) {
        if (ring->open[index].call_seq == call_seq) return &ring->open[index];
    }
    return NULL;
}

void run_tools_waits_on_call_asked(run_tools_waits *ring, const ev_head *head, const call_request *event) {
    ring->last = (run_tools_wait){.call_seq = head->seq, .conn = event->ticket.conn};
}

static void keep_last(run_tools_waits *ring, uint64_t call_seq) {
    if (call_seq == 0u || call_seq != ring->last.call_seq) return;
    for (uint32_t index = 0; index < RUN_TOOLS_WAITS; index++) {
        if (ring->open[index].call_seq != 0u) continue;
        ring->open[index] = ring->last;
        return;
    }
}

void run_tools_waits_on_asked(run_tools_waits *ring, const ev_head *head, const run_asked *event) {
    (void)head;
    if (event->source == RUN_SOURCE_TOOL && event->verb != RUN_VERB_ISSUES) keep_last(ring, event->call_seq);
}

void run_tools_waits_on_start_asked(run_tools_waits *ring, const ev_head *head, const run_start_asked *event) {
    (void)head;
    if (event->source == RUN_SOURCE_TOOL) keep_last(ring, event->call_seq);
}

void run_tools_waits_on_project_asked(run_tools_waits *ring, const ev_head *head, const run_project_asked *event) {
    (void)head;
    if (event->source != RUN_SOURCE_TOOL) return;
    if (event->call_seq == ring->last.call_seq) ring->last.project = event->project;
    keep_last(ring, event->call_seq);
}

void run_tools_waits_on_again_asked(run_tools_waits *ring, const ev_head *head, const run_again_asked *event) {
    (void)head;
    if (event->source == RUN_SOURCE_TOOL) keep_last(ring, event->call_seq);
}

void run_tools_waits_on_answered(run_tools_waits *ring, const ev_head *head, const run_answered *event) {
    (void)head;
    if (event->call_seq == 0u) return;
    for (uint32_t index = 0; index < RUN_TOOLS_WAITS; index++) {
        if (ring->open[index].call_seq == event->call_seq) memset(&ring->open[index], 0, sizeof ring->open[index]);
    }
}

void run_tools_waits_on_started(run_tools_waits *ring, const ev_head *head, const ev_started *event) {
    (void)head;
    (void)event;
    memset(ring, 0, sizeof *ring);
}

void run_tools_patch_on_ready(run_tools_patch *kept, const ev_head *head, const run_patch_ready *event, ev_bytes tail) {
    (void)head;
    if (tail.len != event->rows_bytes || tail.len > sizeof kept->rows) return;
    memset(kept, 0, sizeof *kept);
    kept->run_id = event->run_id;
    kept->bytes = tail.len;
    if (tail.len > 0u) memcpy(kept->rows, tail.bytes, tail.len);
}
