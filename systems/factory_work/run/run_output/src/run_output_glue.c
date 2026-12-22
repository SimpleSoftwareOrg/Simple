#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_output/src/run_output_internal.h"

static void run_output_thunk_stored(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    run_output_on_stored(view, head, &event, out);
}

static void run_output_thunk_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_output_wanted event;
    memcpy(&event, payload, sizeof event);
    run_output_on_wanted(view, head, &event, out);
}

static void run_output_thunk_read(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_output_read event;
    memcpy(&event, payload, sizeof event);
    run_output_on_read(view, head, &event, out);
}

static void run_output_index_thunk_indexed(void *state, const ev_head *head, const unsigned char *payload) {
    run_output_indexed event;
    memcpy(&event, payload, sizeof event);
    run_output_index_on_indexed(state, head, &event);
}

static void run_output_index_thunk_dropped(void *state, const ev_head *head, const unsigned char *payload) {
    run_output_dropped event;
    memcpy(&event, payload, sizeof event);
    run_output_index_on_dropped(state, head, &event);
}

static const ev_emit run_output_stored_emits[] = {
    {.kind = RUN_OUTPUT_DROPPED, .most = 1, .entry = &run_output_dropped_entry},
    {.kind = RUN_OUTPUT_INDEXED, .most = 1, .entry = &run_output_indexed_entry},
};

static const ev_emit run_output_wanted_emits[] = {
    {.kind = RUN_OUTPUT_WINDOW, .most = 1, .entry = &run_output_window_entry},
    {.kind = RUN_OUTPUT_READ, .most = 1, .entry = &run_output_read_entry},
};

static const ev_emit run_output_read_emits[] = {
    {.kind = RUN_OUTPUT_WINDOW, .most = 1, .entry = &run_output_window_entry},
};

static const ev_handler run_output_handlers[] = {
    {.kind = RUN_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry,
     .handle = run_output_thunk_stored, .emits = run_output_stored_emits,
     .emit_count = sizeof run_output_stored_emits / sizeof run_output_stored_emits[0]},
    {.kind = RUN_OUTPUT_WANTED, .least = sizeof(run_output_wanted), .entry = &run_output_wanted_entry,
     .handle = run_output_thunk_wanted, .emits = run_output_wanted_emits,
     .emit_count = sizeof run_output_wanted_emits / sizeof run_output_wanted_emits[0]},
    {.kind = RUN_OUTPUT_READ, .least = sizeof(run_output_read), .entry = &run_output_read_entry,
     .handle = run_output_thunk_read, .emits = run_output_read_emits,
     .emit_count = sizeof run_output_read_emits / sizeof run_output_read_emits[0]},
};

static const ev_fold run_output_index_folds[] = {
    {.kind = RUN_OUTPUT_INDEXED, .least = sizeof(run_output_indexed), .entry = &run_output_indexed_entry,
     .fold = run_output_index_thunk_indexed},
    {.kind = RUN_OUTPUT_DROPPED, .least = sizeof(run_output_dropped), .entry = &run_output_dropped_entry,
     .fold = run_output_index_thunk_dropped},
};

static const ev_selector run_output_selectors[] = {
    {.name = "run.output", .offset = offsetof(run_output_state, index), .bytes = sizeof(run_output_index),
     .folds = run_output_index_folds, .fold_count = sizeof run_output_index_folds / sizeof run_output_index_folds[0]},
};

static const ev_read run_output_reads[] = {
    {.selector = "run.output", .bytes = sizeof(run_output_index)},
    {.selector = "run.table", .bytes = sizeof(run_table)},
};

const ev_module run_output_module = {
    .name = "run.output",
    .handlers = run_output_handlers,
    .handler_count = sizeof run_output_handlers / sizeof run_output_handlers[0],
    .reads = run_output_reads,
    .read_count = sizeof run_output_reads / sizeof run_output_reads[0],
    .selectors = run_output_selectors,
    .selector_count = sizeof run_output_selectors / sizeof run_output_selectors[0],
    .state_bytes = sizeof(run_output_state),
    .scratch_bytes = RUN_OUTPUT_SCRATCH_BYTES,
};

const run_output_index *run_output_read_index(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_output_index));
}

const run_table *run_output_read_table(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(run_table));
}

bool run_output_emit_indexed(ev_out *out, const run_output_indexed *event) {
    unsigned char *payload = ev_reserve(out, RUN_OUTPUT_INDEXED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_output_emit_dropped(ev_out *out, const run_output_dropped *event) {
    unsigned char *payload = ev_reserve(out, RUN_OUTPUT_DROPPED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_output_emit_read(ev_out *out, const run_output_read *event) {
    unsigned char *payload = ev_reserve(out, RUN_OUTPUT_READ, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *run_output_emit_window(ev_out *out, const run_output_window *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_OUTPUT_WINDOW, RUN_OUTPUT_WINDOW_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
