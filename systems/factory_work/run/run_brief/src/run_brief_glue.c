#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_brief/src/run_brief_glue.h"

static void run_brief_thunk_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_brief_wanted event;
    memcpy(&event, payload, sizeof event);
    run_brief_on_wanted(view, head, &event, out);
}

static void run_brief_thunk_exited(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_brief_on_exited(view, head, &event, out);
}

static void run_brief_thunk_stored(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    run_brief_on_stored(view, head, &event, out);
}

static void run_brief_thunk_killed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    run_brief_on_killed(view, head, &event, out);
}

static void run_brief_thunk_timed_out(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    run_brief_on_timed_out(view, head, &event, out);
}

static void run_brief_thunk_unknown(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    run_brief_on_unknown(view, head, &event, out);
}

static void run_brief_thunk_start_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    proc_start_refused event;
    memcpy(&event, payload, sizeof event);
    run_brief_on_start_refused(view, head, &event, out);
}

static void run_brief_thunk_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_refused event;
    memcpy(&event, payload, sizeof event);
    run_brief_on_refused(view, head, &event, out);
}

static void run_brief_thunk_lost(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_lost event;
    memcpy(&event, payload, sizeof event);
    run_brief_on_lost(view, head, &event, out);
}

static void run_brief_thunk_compose(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_brief_compose event;
    memcpy(&event, payload, sizeof event);
    run_brief_on_compose(view, head, &event, out);
}

static void run_brief_thunk_blob(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    io_blob_stored event;
    memcpy(&event, payload, sizeof event);
    run_brief_on_blob(view, head, &event, out);
}

static void run_brief_thunk_stop(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_container_stop event;
    memcpy(&event, payload, sizeof event);
    run_brief_on_stop(view, head, &event, out);
}

static void run_brief_table_thunk_follows(void *state, const ev_head *head, const unsigned char *payload) {
    run_follows event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    run_brief_table_on_follows(state, head, &event, tail);
}

static void run_brief_table_thunk_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    run_brief_wanted event;
    memcpy(&event, payload, sizeof event);
    run_brief_table_on_wanted(state, head, &event);
}

static void run_brief_table_thunk_based(void *state, const ev_head *head, const unsigned char *payload) {
    run_brief_based event;
    memcpy(&event, payload, sizeof event);
    run_brief_table_on_based(state, head, &event);
}

static void run_brief_table_thunk_failed(void *state, const ev_head *head, const unsigned char *payload) {
    run_brief_failed event;
    memcpy(&event, payload, sizeof event);
    run_brief_table_on_failed(state, head, &event);
}

static void run_brief_table_thunk_stored(void *state, const ev_head *head, const unsigned char *payload) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    run_brief_table_on_stored(state, head, &event);
}

static void run_brief_table_thunk_exited(void *state, const ev_head *head, const unsigned char *payload) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_brief_table_on_exited(state, head, &event);
}

static void run_brief_table_thunk_ready(void *state, const ev_head *head, const unsigned char *payload) {
    run_brief_ready event;
    memcpy(&event, payload, sizeof event);
    run_brief_table_on_ready(state, head, &event);
}

static void run_brief_table_thunk_blob(void *state, const ev_head *head, const unsigned char *payload) {
    io_blob_stored event;
    memcpy(&event, payload, sizeof event);
    run_brief_table_on_blob(state, head, &event);
}

static const ev_emit run_brief_wanted_emits[] = {
    {.kind = RUN_BRIEF_FAILED, .most = 1, .entry = &run_brief_failed_entry},
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
};

static const ev_emit run_brief_exited_emits[] = {
    {.kind = RUN_BRIEF_FAILED, .most = 1, .entry = &run_brief_failed_entry},
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
    {.kind = RUN_BRIEF_COMPOSE, .most = 1, .entry = &run_brief_compose_entry},
    {.kind = RUN_BRIEF_READY, .most = 1, .entry = &run_brief_ready_entry},
    {.kind = RUN_CLONE_WANTED, .most = 1, .entry = &run_clone_wanted_entry},
};

static const ev_emit run_brief_stored_emits[] = {
    {.kind = RUN_BRIEF_BASED, .most = 1, .entry = &run_brief_based_entry},
};

static const ev_emit run_brief_end_emits[] = {
    {.kind = RUN_BRIEF_FAILED, .most = 1, .entry = &run_brief_failed_entry},
};

static const ev_emit run_brief_compose_emits[] = {
    {.kind = RUN_BRIEF_FAILED, .most = 1, .entry = &run_brief_failed_entry},
    {.kind = RUN_BRIEF_TITLED, .most = 1, .entry = &run_brief_titled_entry},
    {.kind = RUN_IO_BLOB_PART, .most = 1, .entry = &io_blob_part_entry},
    {.kind = RUN_IO_BLOB_CLOSE, .most = 1, .entry = &io_blob_close_entry},
};

static const ev_emit run_brief_blob_emits[] = {
    {.kind = RUN_BRIEF_FAILED, .most = 1, .entry = &run_brief_failed_entry},
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
};

static const ev_emit run_brief_stop_emits[] = {
    {.kind = RUN_BRIEF_FAILED, .most = 1, .entry = &run_brief_failed_entry},
    {.kind = RUN_PROC_KILL_WANTED, .most = 1, .entry = &proc_kill_wanted_entry},
};

static const ev_handler run_brief_handlers[] = {
    {.kind = RUN_BRIEF_WANTED, .least = sizeof(run_brief_wanted), .entry = &run_brief_wanted_entry,
     .handle = run_brief_thunk_wanted, .emits = run_brief_wanted_emits,
     .emit_count = sizeof run_brief_wanted_emits / sizeof run_brief_wanted_emits[0]},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .handle = run_brief_thunk_exited, .emits = run_brief_exited_emits,
     .emit_count = sizeof run_brief_exited_emits / sizeof run_brief_exited_emits[0]},
    {.kind = RUN_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry,
     .handle = run_brief_thunk_stored, .emits = run_brief_stored_emits,
     .emit_count = sizeof run_brief_stored_emits / sizeof run_brief_stored_emits[0]},
    {.kind = RUN_PROC_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry,
     .handle = run_brief_thunk_killed, .emits = run_brief_end_emits,
     .emit_count = sizeof run_brief_end_emits / sizeof run_brief_end_emits[0]},
    {.kind = RUN_PROC_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry,
     .handle = run_brief_thunk_timed_out, .emits = run_brief_end_emits,
     .emit_count = sizeof run_brief_end_emits / sizeof run_brief_end_emits[0]},
    {.kind = RUN_PROC_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry,
     .handle = run_brief_thunk_unknown, .emits = run_brief_end_emits,
     .emit_count = sizeof run_brief_end_emits / sizeof run_brief_end_emits[0]},
    {.kind = RUN_PROC_START_REFUSED, .least = sizeof(proc_start_refused), .entry = &proc_start_refused_entry,
     .handle = run_brief_thunk_start_refused, .emits = run_brief_end_emits,
     .emit_count = sizeof run_brief_end_emits / sizeof run_brief_end_emits[0]},
    {.kind = RUN_REFUSED, .least = sizeof(run_refused), .entry = &run_refused_entry,
     .handle = run_brief_thunk_refused, .emits = run_brief_end_emits,
     .emit_count = sizeof run_brief_end_emits / sizeof run_brief_end_emits[0]},
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry,
     .handle = run_brief_thunk_lost, .emits = run_brief_end_emits,
     .emit_count = sizeof run_brief_end_emits / sizeof run_brief_end_emits[0]},
    {.kind = RUN_BRIEF_COMPOSE, .least = sizeof(run_brief_compose), .entry = &run_brief_compose_entry,
     .handle = run_brief_thunk_compose, .emits = run_brief_compose_emits,
     .emit_count = sizeof run_brief_compose_emits / sizeof run_brief_compose_emits[0]},
    {.kind = RUN_IO_BLOB_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry,
     .handle = run_brief_thunk_blob, .emits = run_brief_blob_emits,
     .emit_count = sizeof run_brief_blob_emits / sizeof run_brief_blob_emits[0]},
    {.kind = RUN_CONTAINER_STOP, .least = sizeof(run_container_stop), .entry = &run_container_stop_entry,
     .handle = run_brief_thunk_stop, .emits = run_brief_stop_emits,
     .emit_count = sizeof run_brief_stop_emits / sizeof run_brief_stop_emits[0]},
};

static const ev_fold run_brief_table_folds[] = {
    {.kind = RUN_FOLLOWS, .least = sizeof(run_follows), .entry = &run_follows_entry,
     .fold = run_brief_table_thunk_follows},
    {.kind = RUN_BRIEF_WANTED, .least = sizeof(run_brief_wanted), .entry = &run_brief_wanted_entry,
     .fold = run_brief_table_thunk_wanted},
    {.kind = RUN_BRIEF_BASED, .least = sizeof(run_brief_based), .entry = &run_brief_based_entry,
     .fold = run_brief_table_thunk_based},
    {.kind = RUN_BRIEF_FAILED, .least = sizeof(run_brief_failed), .entry = &run_brief_failed_entry,
     .fold = run_brief_table_thunk_failed},
    {.kind = RUN_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry,
     .fold = run_brief_table_thunk_stored},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .fold = run_brief_table_thunk_exited},
    {.kind = RUN_IO_BLOB_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry,
     .fold = run_brief_table_thunk_blob},
    {.kind = RUN_BRIEF_READY, .least = sizeof(run_brief_ready), .entry = &run_brief_ready_entry,
     .fold = run_brief_table_thunk_ready},
};

static const ev_selector run_brief_selectors[] = {
    {.name = "run.brief", .offset = offsetof(run_brief_state, table), .bytes = sizeof(run_brief_table),
     .folds = run_brief_table_folds, .fold_count = sizeof run_brief_table_folds / sizeof run_brief_table_folds[0]},
};

static const ev_read run_brief_reads[] = {
    {.selector = "run.brief", .bytes = sizeof(run_brief_table)},
    {.selector = "run.table", .bytes = sizeof(run_table)},
    {.selector = "run.ledger", .bytes = sizeof(run_ledger_book)},
};

const ev_module run_brief_module = {
    .name = "run.brief",
    .handlers = run_brief_handlers,
    .handler_count = sizeof run_brief_handlers / sizeof run_brief_handlers[0],
    .reads = run_brief_reads,
    .read_count = sizeof run_brief_reads / sizeof run_brief_reads[0],
    .selectors = run_brief_selectors,
    .selector_count = sizeof run_brief_selectors / sizeof run_brief_selectors[0],
    .state_bytes = sizeof(run_brief_state),
    .scratch_bytes = sizeof(run_brief_room),
};

const run_brief_table *run_brief_read_briefs(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_brief_table));
}

const run_table *run_brief_read_runs(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(run_table));
}

const run_ledger_book *run_brief_read_ledger(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(run_ledger_book));
}

unsigned char *run_brief_emit_wanted(ev_out *out, const run_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_WANTED, RUN_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool run_brief_emit_failed(ev_out *out, const run_brief_failed *event) {
    unsigned char *payload = ev_reserve(out, RUN_BRIEF_FAILED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_brief_emit_based(ev_out *out, const run_brief_based *event) {
    unsigned char *payload = ev_reserve(out, RUN_BRIEF_BASED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_brief_emit_compose(ev_out *out, const run_brief_compose *event) {
    unsigned char *payload = ev_reserve(out, RUN_BRIEF_COMPOSE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *run_brief_emit_titled(ev_out *out, const run_brief_titled *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_BRIEF_TITLED, RUN_BRIEF_TITLED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool run_brief_emit_ready(ev_out *out, const run_brief_ready *event) {
    unsigned char *payload = ev_reserve(out, RUN_BRIEF_READY, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_brief_emit_clone(ev_out *out, const run_clone_wanted *event) {
    unsigned char *payload = ev_reserve(out, RUN_CLONE_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *run_brief_emit_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_IO_BLOB_PART, IO_BLOB_PART_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool run_brief_emit_close(ev_out *out, const io_blob_close *event) {
    unsigned char *payload = ev_reserve(out, RUN_IO_BLOB_CLOSE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_brief_emit_kill(ev_out *out, const proc_kill_wanted *event) {
    unsigned char *payload = ev_reserve(out, RUN_PROC_KILL_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
