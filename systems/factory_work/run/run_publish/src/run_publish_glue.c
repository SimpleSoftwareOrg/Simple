#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_publish/src/run_publish_glue.h"

static void run_publish_thunk_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    run_publish_wanted event;
    memcpy(&event, payload, sizeof event);
    run_publish_on_wanted(view, head, &event, out);
}

static void run_publish_thunk_exited(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_publish_on_exited(view, head, &event, out);
}

static void run_publish_thunk_stored(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    run_publish_on_stored(view, head, &event, out);
}

static void run_publish_thunk_killed(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    run_publish_on_killed(view, head, &event, out);
}

static void run_publish_thunk_timed_out(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    run_publish_on_timed_out(view, head, &event, out);
}

static void run_publish_thunk_unknown(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    run_publish_on_unknown(view, head, &event, out);
}

static void run_publish_thunk_start_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                            ev_out *out) {
    proc_start_refused event;
    memcpy(&event, payload, sizeof event);
    run_publish_on_start_refused(view, head, &event, out);
}

static void run_publish_thunk_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    run_refused event;
    memcpy(&event, payload, sizeof event);
    run_publish_on_refused(view, head, &event, out);
}

static void run_publish_thunk_lost(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                   ev_out *out) {
    run_lost event;
    memcpy(&event, payload, sizeof event);
    run_publish_on_lost(view, head, &event, out);
}

static void run_publish_thunk_blob(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                   ev_out *out) {
    io_blob_stored event;
    memcpy(&event, payload, sizeof event);
    run_publish_on_blob(view, head, &event, out);
}

static void run_publish_thunk_boot(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                   ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    run_publish_on_boot(view, head, &event, out);
}

static void run_publish_table_thunk_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    run_publish_wanted event;
    memcpy(&event, payload, sizeof event);
    run_publish_table_on_wanted(state, head, &event);
}

static void run_publish_table_thunk_asked(void *state, const ev_head *head, const unsigned char *payload) {
    run_wanted event;
    memcpy(&event, payload, sizeof event);
    run_publish_table_on_asked(state, head, &event);
}

static void run_publish_table_thunk_found(void *state, const ev_head *head, const unsigned char *payload) {
    run_publish_found event;
    memcpy(&event, payload, sizeof event);
    run_publish_table_on_found(state, head, &event);
}

static void run_publish_table_thunk_failed(void *state, const ev_head *head, const unsigned char *payload) {
    run_publish_failed event;
    memcpy(&event, payload, sizeof event);
    run_publish_table_on_failed(state, head, &event);
}

static void run_publish_table_thunk_exited(void *state, const ev_head *head, const unsigned char *payload) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_publish_table_on_exited(state, head, &event);
}

static void run_publish_table_thunk_blob(void *state, const ev_head *head, const unsigned char *payload) {
    io_blob_stored event;
    memcpy(&event, payload, sizeof event);
    run_publish_table_on_blob(state, head, &event);
}

static void run_publish_table_thunk_published(void *state, const ev_head *head, const unsigned char *payload) {
    run_published event;
    memcpy(&event, payload, sizeof event);
    run_publish_table_on_published(state, head, &event);
}

static const ev_emit run_publish_wanted_emits[] = {
    {.kind = RUN_PUBLISH_FAILED, .most = 1, .entry = &run_publish_failed_entry},
    {.kind = RUN_IO_BLOB_PART, .most = 2, .entry = &io_blob_part_entry},
    {.kind = RUN_IO_BLOB_CLOSE, .most = 2, .entry = &io_blob_close_entry},
};

static const ev_emit run_publish_exited_emits[] = {
    {.kind = RUN_PUBLISH_FAILED, .most = 1, .entry = &run_publish_failed_entry},
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
    {.kind = RUN_PUBLISHED, .most = 1, .entry = &run_published_entry},
};

static const ev_emit run_publish_stored_emits[] = {
    {.kind = RUN_PUBLISH_FOUND, .most = 1, .entry = &run_publish_found_entry},
};

static const ev_emit run_publish_blob_emits[] = {
    {.kind = RUN_PUBLISH_FAILED, .most = 1, .entry = &run_publish_failed_entry},
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
};

static const ev_emit run_publish_end_emits[] = {
    {.kind = RUN_PUBLISH_FAILED, .most = 1, .entry = &run_publish_failed_entry},
};

static const ev_emit run_publish_boot_emits[] = {
    {.kind = RUN_PUBLISH_FAILED, .most = RUN_PUBLISH_SLOTS, .entry = &run_publish_failed_entry},
};

static const ev_handler run_publish_handlers[] = {
    {.kind = RUN_PUBLISH_WANTED, .least = sizeof(run_publish_wanted), .entry = &run_publish_wanted_entry,
     .handle = run_publish_thunk_wanted, .emits = run_publish_wanted_emits,
     .emit_count = sizeof run_publish_wanted_emits / sizeof run_publish_wanted_emits[0]},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .handle = run_publish_thunk_exited, .emits = run_publish_exited_emits,
     .emit_count = sizeof run_publish_exited_emits / sizeof run_publish_exited_emits[0]},
    {.kind = RUN_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry,
     .handle = run_publish_thunk_stored, .emits = run_publish_stored_emits,
     .emit_count = sizeof run_publish_stored_emits / sizeof run_publish_stored_emits[0]},
    {.kind = RUN_PROC_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry,
     .handle = run_publish_thunk_killed, .emits = run_publish_end_emits,
     .emit_count = sizeof run_publish_end_emits / sizeof run_publish_end_emits[0]},
    {.kind = RUN_PROC_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry,
     .handle = run_publish_thunk_timed_out, .emits = run_publish_end_emits,
     .emit_count = sizeof run_publish_end_emits / sizeof run_publish_end_emits[0]},
    {.kind = RUN_PROC_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry,
     .handle = run_publish_thunk_unknown, .emits = run_publish_end_emits,
     .emit_count = sizeof run_publish_end_emits / sizeof run_publish_end_emits[0]},
    {.kind = RUN_PROC_START_REFUSED, .least = sizeof(proc_start_refused), .entry = &proc_start_refused_entry,
     .handle = run_publish_thunk_start_refused, .emits = run_publish_end_emits,
     .emit_count = sizeof run_publish_end_emits / sizeof run_publish_end_emits[0]},
    {.kind = RUN_REFUSED, .least = sizeof(run_refused), .entry = &run_refused_entry,
     .handle = run_publish_thunk_refused, .emits = run_publish_end_emits,
     .emit_count = sizeof run_publish_end_emits / sizeof run_publish_end_emits[0]},
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry,
     .handle = run_publish_thunk_lost, .emits = run_publish_end_emits,
     .emit_count = sizeof run_publish_end_emits / sizeof run_publish_end_emits[0]},
    {.kind = RUN_IO_BLOB_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry,
     .handle = run_publish_thunk_blob, .emits = run_publish_blob_emits,
     .emit_count = sizeof run_publish_blob_emits / sizeof run_publish_blob_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = run_publish_thunk_boot, .emits = run_publish_boot_emits,
     .emit_count = sizeof run_publish_boot_emits / sizeof run_publish_boot_emits[0]},
};

static const ev_fold run_publish_table_folds[] = {
    {.kind = RUN_PUBLISH_WANTED, .least = sizeof(run_publish_wanted), .entry = &run_publish_wanted_entry,
     .fold = run_publish_table_thunk_wanted},
    {.kind = RUN_WANTED, .least = sizeof(run_wanted), .entry = &run_wanted_entry,
     .fold = run_publish_table_thunk_asked},
    {.kind = RUN_PUBLISH_FOUND, .least = sizeof(run_publish_found), .entry = &run_publish_found_entry,
     .fold = run_publish_table_thunk_found},
    {.kind = RUN_PUBLISH_FAILED, .least = sizeof(run_publish_failed), .entry = &run_publish_failed_entry,
     .fold = run_publish_table_thunk_failed},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .fold = run_publish_table_thunk_exited},
    {.kind = RUN_IO_BLOB_STORED, .least = sizeof(io_blob_stored), .entry = &io_blob_stored_entry,
     .fold = run_publish_table_thunk_blob},
    {.kind = RUN_PUBLISHED, .least = sizeof(run_published), .entry = &run_published_entry,
     .fold = run_publish_table_thunk_published},
};

static const ev_selector run_publish_selectors[] = {
    {.name = "run.publish", .offset = offsetof(run_publish_state, table), .bytes = sizeof(run_publish_table),
     .folds = run_publish_table_folds,
     .fold_count = sizeof run_publish_table_folds / sizeof run_publish_table_folds[0]},
};

static const ev_read run_publish_reads[] = {
    {.selector = "run.publish", .bytes = sizeof(run_publish_table)},
    {.selector = "run.table", .bytes = sizeof(run_table)},
    {.selector = "run.ledger", .bytes = sizeof(run_ledger_book)},
};

const ev_module run_publish_module = {
    .name = "run.publish",
    .handlers = run_publish_handlers,
    .handler_count = sizeof run_publish_handlers / sizeof run_publish_handlers[0],
    .reads = run_publish_reads,
    .read_count = sizeof run_publish_reads / sizeof run_publish_reads[0],
    .selectors = run_publish_selectors,
    .selector_count = sizeof run_publish_selectors / sizeof run_publish_selectors[0],
    .state_bytes = sizeof(run_publish_state),
    .scratch_bytes = sizeof(run_publish_room),
};

const run_publish_table *run_publish_read_table(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_publish_table));
}

const run_table *run_publish_read_runs(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(run_table));
}

const run_ledger_book *run_publish_read_ledger(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(run_ledger_book));
}

unsigned char *run_publish_emit_run(ev_out *out, const run_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_WANTED, RUN_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *run_publish_emit_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_IO_BLOB_PART, IO_BLOB_PART_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool run_publish_emit_close(ev_out *out, const io_blob_close *event) {
    unsigned char *payload = ev_reserve(out, RUN_IO_BLOB_CLOSE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_publish_emit_failed(ev_out *out, const run_publish_failed *event) {
    unsigned char *payload = ev_reserve(out, RUN_PUBLISH_FAILED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_publish_emit_found(ev_out *out, const run_publish_found *event) {
    unsigned char *payload = ev_reserve(out, RUN_PUBLISH_FOUND, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_publish_emit_published(ev_out *out, const run_published *event) {
    unsigned char *payload = ev_reserve(out, RUN_PUBLISHED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
