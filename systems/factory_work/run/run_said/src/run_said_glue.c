#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_said/src/run_said_glue.h"

static void run_said_thunk_blob(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    io_blob_stored event;
    memcpy(&event, payload, sizeof event);
    run_said_on_blob(view, head, &event, out);
}

static void run_said_thunk_stored(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    run_said_on_stored(view, head, &event, out);
}

static void run_said_thunk_exited(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_said_on_exited(view, head, &event, out);
}

static void run_said_thunk_killed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    run_said_on_killed(view, head, &event, out);
}

static void run_said_thunk_timed_out(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    run_said_on_timed_out(view, head, &event, out);
}

static void run_said_thunk_unknown(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    run_said_on_unknown(view, head, &event, out);
}

static void run_said_thunk_start_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_start_refused event;
    memcpy(&event, payload, sizeof event);
    run_said_on_start_refused(view, head, &event, out);
}

static void run_said_thunk_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_refused event;
    memcpy(&event, payload, sizeof event);
    run_said_on_refused(view, head, &event, out);
}

static void run_said_thunk_lost(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_lost event;
    memcpy(&event, payload, sizeof event);
    run_said_on_lost(view, head, &event, out);
}

static void run_said_thunk_boot(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    run_said_on_boot(view, head, &event, out);
}

static void run_said_table_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    proc_started event;
    memcpy(&event, payload, sizeof event);
    run_said_table_on_started(state, head, &event);
}

static void run_said_table_thunk_stored(void *state, const ev_head *head, const unsigned char *payload) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    run_said_table_on_stored(state, head, &event);
}

static void run_said_table_thunk_exited(void *state, const ev_head *head, const unsigned char *payload) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_said_table_on_exited(state, head, &event);
}

static void run_said_table_thunk_killed(void *state, const ev_head *head, const unsigned char *payload) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    run_said_table_on_killed(state, head, &event);
}

static void run_said_table_thunk_timed_out(void *state, const ev_head *head, const unsigned char *payload) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    run_said_table_on_timed_out(state, head, &event);
}

static void run_said_table_thunk_unknown(void *state, const ev_head *head, const unsigned char *payload) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    run_said_table_on_unknown(state, head, &event);
}

static void run_said_table_thunk_lost(void *state, const ev_head *head, const unsigned char *payload) {
    run_lost event;
    memcpy(&event, payload, sizeof event);
    run_said_table_on_lost(state, head, &event);
}

static void run_said_table_thunk_close(void *state, const ev_head *head, const unsigned char *payload) {
    io_blob_close event;
    memcpy(&event, payload, sizeof event);
    run_said_table_on_close(state, head, &event);
}

static void run_said_table_thunk_blob(void *state, const ev_head *head, const unsigned char *payload) {
    io_blob_stored event;
    memcpy(&event, payload, sizeof event);
    run_said_table_on_blob(state, head, &event);
}

static void run_said_table_thunk_ready(void *state, const ev_head *head, const unsigned char *payload) {
    run_said_ready event;
    memcpy(&event, payload, sizeof event);
    run_said_table_on_ready(state, head, &event);
}

static const ev_emit run_said_blob_emits[] = {
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
    {.kind = RUN_SAID_READY, .most = 1, .entry = &run_said_ready_entry},
};

static const ev_emit run_said_ready_emits[] = {
    {.kind = RUN_SAID_READY, .most = 1, .entry = &run_said_ready_entry},
};

static const ev_emit run_said_end_emits[] = {
    {.kind = RUN_IO_BLOB_PART, .most = 1, .entry = &io_blob_part_entry},
    {.kind = RUN_IO_BLOB_CLOSE, .most = 1, .entry = &io_blob_close_entry},
    {.kind = RUN_SAID_READY, .most = 1, .entry = &run_said_ready_entry},
};

static const ev_emit run_said_boot_emits[] = {
    {.kind = RUN_SAID_READY, .most = RUN_SAID_SLOTS, .entry = &run_said_ready_entry},
};

static const ev_handler run_said_handlers[] = {
    {.kind = RUN_IO_BLOB_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry,
     .handle = run_said_thunk_blob, .emits = run_said_blob_emits,
     .emit_count = sizeof run_said_blob_emits / sizeof run_said_blob_emits[0]},
    {.kind = RUN_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry,
     .handle = run_said_thunk_stored, .emits = run_said_ready_emits,
     .emit_count = sizeof run_said_ready_emits / sizeof run_said_ready_emits[0]},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .handle = run_said_thunk_exited, .emits = run_said_end_emits,
     .emit_count = sizeof run_said_end_emits / sizeof run_said_end_emits[0]},
    {.kind = RUN_PROC_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry,
     .handle = run_said_thunk_killed, .emits = run_said_end_emits,
     .emit_count = sizeof run_said_end_emits / sizeof run_said_end_emits[0]},
    {.kind = RUN_PROC_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry,
     .handle = run_said_thunk_timed_out, .emits = run_said_end_emits,
     .emit_count = sizeof run_said_end_emits / sizeof run_said_end_emits[0]},
    {.kind = RUN_PROC_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry,
     .handle = run_said_thunk_unknown, .emits = run_said_end_emits,
     .emit_count = sizeof run_said_end_emits / sizeof run_said_end_emits[0]},
    {.kind = RUN_PROC_START_REFUSED, .least = sizeof(proc_start_refused), .entry = &proc_start_refused_entry,
     .handle = run_said_thunk_start_refused, .emits = run_said_ready_emits,
     .emit_count = sizeof run_said_ready_emits / sizeof run_said_ready_emits[0]},
    {.kind = RUN_REFUSED, .least = sizeof(run_refused), .entry = &run_refused_entry,
     .handle = run_said_thunk_refused, .emits = run_said_ready_emits,
     .emit_count = sizeof run_said_ready_emits / sizeof run_said_ready_emits[0]},
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry,
     .handle = run_said_thunk_lost, .emits = run_said_ready_emits,
     .emit_count = sizeof run_said_ready_emits / sizeof run_said_ready_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = run_said_thunk_boot, .emits = run_said_boot_emits,
     .emit_count = sizeof run_said_boot_emits / sizeof run_said_boot_emits[0]},
};

static const ev_fold run_said_table_folds[] = {
    {.kind = RUN_PROC_STARTED, .least = sizeof(proc_started), .entry = &proc_started_entry,
     .fold = run_said_table_thunk_started},
    {.kind = RUN_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry,
     .fold = run_said_table_thunk_stored},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .fold = run_said_table_thunk_exited},
    {.kind = RUN_PROC_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry,
     .fold = run_said_table_thunk_killed},
    {.kind = RUN_PROC_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry,
     .fold = run_said_table_thunk_timed_out},
    {.kind = RUN_PROC_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry,
     .fold = run_said_table_thunk_unknown},
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry,
     .fold = run_said_table_thunk_lost},
    {.kind = RUN_IO_BLOB_CLOSE, .least = sizeof(io_blob_close), .entry = &io_blob_close_entry,
     .fold = run_said_table_thunk_close},
    {.kind = RUN_IO_BLOB_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry,
     .fold = run_said_table_thunk_blob},
    {.kind = RUN_SAID_READY, .least = sizeof(run_said_ready), .entry = &run_said_ready_entry,
     .fold = run_said_table_thunk_ready},
};

static const ev_selector run_said_selectors[] = {
    {.name = "run.said", .offset = offsetof(run_said_state, table), .bytes = sizeof(run_said_table),
     .folds = run_said_table_folds, .fold_count = sizeof run_said_table_folds / sizeof run_said_table_folds[0]},
};

static const ev_read run_said_reads[] = {
    {.selector = "run.said", .bytes = sizeof(run_said_table)},
    {.selector = "run.table", .bytes = sizeof(run_table)},
};

const ev_module run_said_module = {
    .name = "run.said",
    .handlers = run_said_handlers,
    .handler_count = sizeof run_said_handlers / sizeof run_said_handlers[0],
    .reads = run_said_reads,
    .read_count = sizeof run_said_reads / sizeof run_said_reads[0],
    .selectors = run_said_selectors,
    .selector_count = sizeof run_said_selectors / sizeof run_said_selectors[0],
    .state_bytes = sizeof(run_said_state),
};

const run_said_table *run_said_read_table(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_said_table));
}

const run_table *run_said_read_runs(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(run_table));
}

unsigned char *run_said_emit_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_IO_BLOB_PART, IO_BLOB_PART_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *run_said_emit_wanted(ev_out *out, const run_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_WANTED, RUN_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool run_said_emit_close(ev_out *out, const io_blob_close *event) {
    unsigned char *payload = ev_reserve(out, RUN_IO_BLOB_CLOSE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_said_emit_ready(ev_out *out, const run_said_ready *event) {
    unsigned char *payload = ev_reserve(out, RUN_SAID_READY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
