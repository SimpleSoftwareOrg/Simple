#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/nodework/nodebook/src/nodebook_glue.h"

static void nodebook_thunk_job_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    nodework_job_wanted event;
    memcpy(&event, payload, sizeof event);
    nodebook_on_job_wanted(view, head, &event, out);
}

static void nodebook_thunk_report(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    nodework_report event;
    memcpy(&event, payload, sizeof event);
    nodebook_on_report(view, head, &event, out);
}

static void nodebook_thunk_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    nodework_refused event;
    memcpy(&event, payload, sizeof event);
    nodebook_on_refused(view, head, &event, out);
}

static void nodebook_thunk_node_changed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    nodework_node_changed event;
    memcpy(&event, payload, sizeof event);
    nodebook_on_node_changed(view, head, &event, out);
}

static void nodebook_thunk_placed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    nodework_placed event;
    memcpy(&event, payload, sizeof event);
    nodebook_on_placed(view, head, &event, out);
}

static void nodebook_thunk_ended(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    nodework_ended event;
    memcpy(&event, payload, sizeof event);
    nodebook_on_ended(view, head, &event, out);
}

static void nodebook_thunk_not_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    nodework_not_started event;
    memcpy(&event, payload, sizeof event);
    nodebook_on_not_started(view, head, &event, out);
}

static void nodebook_thunk_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    nodebook_on_started(view, head, &event, out);
}

static void nodebook_book_thunk_job_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    nodework_job_wanted event;
    memcpy(&event, payload, sizeof event);
    nodebook_book_on_job_wanted(state, head, &event);
}

static void nodebook_book_thunk_placed(void *state, const ev_head *head, const unsigned char *payload) {
    nodework_placed event;
    memcpy(&event, payload, sizeof event);
    nodebook_book_on_placed(state, head, &event);
}

static void nodebook_book_thunk_want(void *state, const ev_head *head, const unsigned char *payload) {
    nodework_want event;
    memcpy(&event, payload, sizeof event);
    nodebook_book_on_want(state, head, &event);
}

static void nodebook_book_thunk_report(void *state, const ev_head *head, const unsigned char *payload) {
    nodework_report event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    nodebook_book_on_report(state, head, &event, tail);
}

static void nodebook_book_thunk_ended(void *state, const ev_head *head, const unsigned char *payload) {
    nodework_ended event;
    memcpy(&event, payload, sizeof event);
    nodebook_book_on_ended(state, head, &event);
}

static void nodebook_book_thunk_not_started(void *state, const ev_head *head, const unsigned char *payload) {
    nodework_not_started event;
    memcpy(&event, payload, sizeof event);
    nodebook_book_on_not_started(state, head, &event);
}

static void nodebook_book_thunk_node_changed(void *state, const ev_head *head, const unsigned char *payload) {
    nodework_node_changed event;
    memcpy(&event, payload, sizeof event);
    nodebook_book_on_node_changed(state, head, &event);
}

static void nodebook_book_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    nodebook_book_on_started(state, head, &event);
}

static const ev_entry *const nodebook_slots[] = {
    &nodework_job_wanted_entry, &nodework_report_entry, &nodework_refused_entry,
    &nodework_node_changed_entry, &nodework_placed_entry, &nodework_ended_entry,
    &nodework_not_started_entry, &nodework_job_dropped_entry, &nodework_want_entry,
    &nodework_look_entry,
};

static const ev_emit nodebook_job_wanted_emits[] = {
    {.kind = NODEBOOK_SLOT_JOB_DROPPED, .most = 1, .entry = &nodework_job_dropped_entry},
    {.kind = NODEBOOK_SLOT_LOOK, .most = 1, .entry = &nodework_look_entry},
};

static const ev_emit nodebook_report_emits[] = {
    {.kind = NODEBOOK_SLOT_ENDED, .most = NODEWORK_TRIES_MOST, .entry = &nodework_ended_entry},
    {.kind = NODEBOOK_SLOT_NOT_STARTED, .most = NODEWORK_TRIES_MOST, .entry = &nodework_not_started_entry},
    {.kind = NODEBOOK_SLOT_WANT, .most = NODEBOOK_ORDERS_MOST, .entry = &nodework_want_entry},
    {.kind = NODEBOOK_SLOT_LOOK, .most = 1, .entry = &nodework_look_entry},
};

static const ev_emit nodebook_refused_emits[] = {
    {.kind = NODEBOOK_SLOT_NOT_STARTED, .most = 1, .entry = &nodework_not_started_entry},
    {.kind = NODEBOOK_SLOT_LOOK, .most = 1, .entry = &nodework_look_entry},
};

static const ev_emit nodebook_node_changed_emits[] = {
    {.kind = NODEBOOK_SLOT_LOOK, .most = 1, .entry = &nodework_look_entry},
};

static const ev_emit nodebook_placed_emits[] = {
    {.kind = NODEBOOK_SLOT_WANT, .most = 1, .entry = &nodework_want_entry},
};

static const ev_emit nodebook_ended_emits[] = {
    {.kind = NODEBOOK_SLOT_JOB_DROPPED, .most = 1, .entry = &nodework_job_dropped_entry},
    {.kind = NODEBOOK_SLOT_WANT, .most = 1, .entry = &nodework_want_entry},
};

static const ev_emit nodebook_not_started_emits[] = {
    {.kind = NODEBOOK_SLOT_JOB_DROPPED, .most = 1, .entry = &nodework_job_dropped_entry},
    {.kind = NODEBOOK_SLOT_WANT, .most = 1, .entry = &nodework_want_entry},
};

static const ev_emit nodebook_started_emits[] = {
    {.kind = NODEBOOK_SLOT_LOOK, .most = 1, .entry = &nodework_look_entry},
};

static const ev_handler nodebook_handlers[] = {
    {.kind = NODEBOOK_SLOT_JOB_WANTED, .least = sizeof(nodework_job_wanted), .entry = &nodework_job_wanted_entry,
     .handle = nodebook_thunk_job_wanted, .emits = nodebook_job_wanted_emits,
     .emit_count = sizeof nodebook_job_wanted_emits / sizeof nodebook_job_wanted_emits[0]},
    {.kind = NODEBOOK_SLOT_REPORT, .least = sizeof(nodework_report), .entry = &nodework_report_entry,
     .handle = nodebook_thunk_report, .emits = nodebook_report_emits,
     .emit_count = sizeof nodebook_report_emits / sizeof nodebook_report_emits[0]},
    {.kind = NODEBOOK_SLOT_REFUSED, .least = sizeof(nodework_refused), .entry = &nodework_refused_entry,
     .handle = nodebook_thunk_refused, .emits = nodebook_refused_emits,
     .emit_count = sizeof nodebook_refused_emits / sizeof nodebook_refused_emits[0]},
    {.kind = NODEBOOK_SLOT_NODE_CHANGED, .least = sizeof(nodework_node_changed), .entry = &nodework_node_changed_entry,
     .handle = nodebook_thunk_node_changed, .emits = nodebook_node_changed_emits,
     .emit_count = sizeof nodebook_node_changed_emits / sizeof nodebook_node_changed_emits[0]},
    {.kind = NODEBOOK_SLOT_PLACED, .least = sizeof(nodework_placed), .entry = &nodework_placed_entry,
     .handle = nodebook_thunk_placed, .emits = nodebook_placed_emits,
     .emit_count = sizeof nodebook_placed_emits / sizeof nodebook_placed_emits[0]},
    {.kind = NODEBOOK_SLOT_ENDED, .least = sizeof(nodework_ended), .entry = &nodework_ended_entry,
     .handle = nodebook_thunk_ended, .emits = nodebook_ended_emits,
     .emit_count = sizeof nodebook_ended_emits / sizeof nodebook_ended_emits[0]},
    {.kind = NODEBOOK_SLOT_NOT_STARTED, .least = sizeof(nodework_not_started), .entry = &nodework_not_started_entry,
     .handle = nodebook_thunk_not_started, .emits = nodebook_not_started_emits,
     .emit_count = sizeof nodebook_not_started_emits / sizeof nodebook_not_started_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = nodebook_thunk_started, .emits = nodebook_started_emits,
     .emit_count = sizeof nodebook_started_emits / sizeof nodebook_started_emits[0]},
};

static const ev_fold nodebook_book_folds[] = {
    {.kind = NODEBOOK_SLOT_JOB_WANTED, .least = sizeof(nodework_job_wanted), .entry = &nodework_job_wanted_entry,
     .fold = nodebook_book_thunk_job_wanted},
    {.kind = NODEBOOK_SLOT_PLACED, .least = sizeof(nodework_placed), .entry = &nodework_placed_entry,
     .fold = nodebook_book_thunk_placed},
    {.kind = NODEBOOK_SLOT_WANT, .least = sizeof(nodework_want), .entry = &nodework_want_entry,
     .fold = nodebook_book_thunk_want},
    {.kind = NODEBOOK_SLOT_REPORT, .least = sizeof(nodework_report), .entry = &nodework_report_entry,
     .fold = nodebook_book_thunk_report},
    {.kind = NODEBOOK_SLOT_ENDED, .least = sizeof(nodework_ended), .entry = &nodework_ended_entry,
     .fold = nodebook_book_thunk_ended},
    {.kind = NODEBOOK_SLOT_NOT_STARTED, .least = sizeof(nodework_not_started), .entry = &nodework_not_started_entry,
     .fold = nodebook_book_thunk_not_started},
    {.kind = NODEBOOK_SLOT_NODE_CHANGED, .least = sizeof(nodework_node_changed), .entry = &nodework_node_changed_entry,
     .fold = nodebook_book_thunk_node_changed},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = nodebook_book_thunk_started},
};

static const ev_selector nodebook_selectors[] = {
    {.name = "nodework.book", .offset = 0, .bytes = sizeof(nodebook_state), .folds = nodebook_book_folds,
     .fold_count = sizeof nodebook_book_folds / sizeof nodebook_book_folds[0]},
};

static const ev_read nodebook_reads[] = {
    {.selector = "nodework.book", .bytes = sizeof(nodebook_state)},
};

const ev_module nodebook_module = {
    .name = "nodework.nodebook",
    .handlers = nodebook_handlers,
    .handler_count = sizeof nodebook_handlers / sizeof nodebook_handlers[0],
    .reads = nodebook_reads,
    .read_count = sizeof nodebook_reads / sizeof nodebook_reads[0],
    .selectors = nodebook_selectors,
    .selector_count = sizeof nodebook_selectors / sizeof nodebook_selectors[0],
    .slots = nodebook_slots,
    .slot_count = sizeof nodebook_slots / sizeof nodebook_slots[0],
    .state_bytes = sizeof(nodebook_state),
};

const nodebook_state *nodebook_read_book(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(nodebook_state));
}

bool nodebook_emit_want(ev_out *out, const nodework_want *event) {
    unsigned char *payload = ev_reserve(out, NODEBOOK_SLOT_WANT, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool nodebook_emit_ended(ev_out *out, const nodework_ended *event) {
    unsigned char *payload = ev_reserve(out, NODEBOOK_SLOT_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool nodebook_emit_not_started(ev_out *out, const nodework_not_started *event) {
    unsigned char *payload = ev_reserve(out, NODEBOOK_SLOT_NOT_STARTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool nodebook_emit_job_dropped(ev_out *out, const nodework_job_dropped *event) {
    unsigned char *payload = ev_reserve(out, NODEBOOK_SLOT_JOB_DROPPED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool nodebook_emit_look(ev_out *out, const nodework_look *event) {
    unsigned char *payload = ev_reserve(out, NODEBOOK_SLOT_LOOK, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
