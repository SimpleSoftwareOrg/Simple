#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/nodework/nodeplace/src/nodeplace_glue.h"

static void nodeplace_thunk_look(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    nodework_look event;
    memcpy(&event, payload, sizeof event);
    nodeplace_on_look(view, head, &event, out);
}

static void nodeplace_arrivals_thunk_job_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    nodework_job_wanted event;
    memcpy(&event, payload, sizeof event);
    nodeplace_arrivals_on_job_wanted(state, head, &event);
}

static void nodeplace_arrivals_thunk_ended(void *state, const ev_head *head, const unsigned char *payload) {
    nodework_ended event;
    memcpy(&event, payload, sizeof event);
    nodeplace_arrivals_on_ended(state, head, &event);
}

static void nodeplace_arrivals_thunk_job_dropped(void *state, const ev_head *head, const unsigned char *payload) {
    nodework_job_dropped event;
    memcpy(&event, payload, sizeof event);
    nodeplace_arrivals_on_job_dropped(state, head, &event);
}

static const ev_entry *const nodeplace_slots[] = {
    &nodework_look_entry, &nodework_placed_entry, &nodework_job_wanted_entry, &nodework_ended_entry,
    &nodework_job_dropped_entry,
};

static const ev_emit nodeplace_look_emits[] = {
    {.kind = NODEPLACE_SLOT_PLACED, .most = NODEPLACE_MOST, .entry = &nodework_placed_entry},
};

static const ev_handler nodeplace_handlers[] = {
    {.kind = NODEPLACE_SLOT_LOOK, .least = sizeof(nodework_look), .entry = &nodework_look_entry,
     .handle = nodeplace_thunk_look, .emits = nodeplace_look_emits,
     .emit_count = sizeof nodeplace_look_emits / sizeof nodeplace_look_emits[0]},
};

static const ev_fold nodeplace_arrivals_folds[] = {
    {.kind = NODEPLACE_SLOT_JOB_WANTED, .least = sizeof(nodework_job_wanted), .entry = &nodework_job_wanted_entry,
     .fold = nodeplace_arrivals_thunk_job_wanted},
    {.kind = NODEPLACE_SLOT_ENDED, .least = sizeof(nodework_ended), .entry = &nodework_ended_entry,
     .fold = nodeplace_arrivals_thunk_ended},
    {.kind = NODEPLACE_SLOT_JOB_DROPPED, .least = sizeof(nodework_job_dropped), .entry = &nodework_job_dropped_entry,
     .fold = nodeplace_arrivals_thunk_job_dropped},
};

static const ev_selector nodeplace_selectors[] = {
    {.name = "nodework.placement", .offset = offsetof(nodeplace_state, setup), .bytes = sizeof(nodeplace_setup)},
    {.name = "nodework.arrivals", .offset = offsetof(nodeplace_state, arrivals), .bytes = sizeof(nodeplace_arrivals),
     .folds = nodeplace_arrivals_folds,
     .fold_count = sizeof nodeplace_arrivals_folds / sizeof nodeplace_arrivals_folds[0]},
};

static const ev_read nodeplace_reads[] = {
    {.selector = "nodework.book", .bytes = sizeof(nodebook_state)},
    {.selector = "nodework.placement", .bytes = sizeof(nodeplace_setup)},
    {.selector = "nodework.arrivals", .bytes = sizeof(nodeplace_arrivals)},
};

const ev_module nodeplace_module = {
    .name = "nodework.nodeplace",
    .handlers = nodeplace_handlers,
    .handler_count = sizeof nodeplace_handlers / sizeof nodeplace_handlers[0],
    .reads = nodeplace_reads,
    .read_count = sizeof nodeplace_reads / sizeof nodeplace_reads[0],
    .selectors = nodeplace_selectors,
    .selector_count = sizeof nodeplace_selectors / sizeof nodeplace_selectors[0],
    .slots = nodeplace_slots,
    .slot_count = sizeof nodeplace_slots / sizeof nodeplace_slots[0],
    .state_bytes = sizeof(nodeplace_state),
    .scratch_bytes = sizeof(nodeplace_scratch),
};

const nodebook_state *nodeplace_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(nodebook_state));
}

const nodeplace_setup *nodeplace_read_setup(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(nodeplace_setup));
}

const nodeplace_arrivals *nodeplace_read_arrivals(const ev_view *view) {
    enum { row = 2 };
    return ev_view_state(view, row, sizeof(nodeplace_arrivals));
}

void nodeplace_emit_placed(ev_out *out, const nodework_placed *event) {
    unsigned char *payload = ev_reserve(out, NODEPLACE_SLOT_PLACED, sizeof *event);
    if (payload == NULL) return;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
}
