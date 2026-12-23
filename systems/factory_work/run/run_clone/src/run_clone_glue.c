#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_clone/src/run_clone_glue.h"

static void run_clone_thunk_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_clone_wanted event;
    memcpy(&event, payload, sizeof event);
    run_clone_on_wanted(view, head, &event, out);
}

static void run_clone_thunk_exited(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_clone_on_exited(view, head, &event, out);
}

static void run_clone_thunk_stored(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    run_clone_on_stored(view, head, &event, out);
}

static void run_clone_thunk_killed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    run_clone_on_killed(view, head, &event, out);
}

static void run_clone_thunk_timed_out(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    run_clone_on_timed_out(view, head, &event, out);
}

static void run_clone_thunk_unknown(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    run_clone_on_unknown(view, head, &event, out);
}

static void run_clone_thunk_start_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    proc_start_refused event;
    memcpy(&event, payload, sizeof event);
    run_clone_on_start_refused(view, head, &event, out);
}

static void run_clone_thunk_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_refused event;
    memcpy(&event, payload, sizeof event);
    run_clone_on_refused(view, head, &event, out);
}

static void run_clone_thunk_lost(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_lost event;
    memcpy(&event, payload, sizeof event);
    run_clone_on_lost(view, head, &event, out);
}

static void run_clone_thunk_stop(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_container_stop event;
    memcpy(&event, payload, sizeof event);
    run_clone_on_stop(view, head, &event, out);
}

static void run_clone_thunk_check(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_clone_check event;
    memcpy(&event, payload, sizeof event);
    run_clone_on_check(view, head, &event, out);
}

static void run_clone_table_thunk_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    run_clone_wanted event;
    memcpy(&event, payload, sizeof event);
    run_clone_table_on_wanted(state, head, &event);
}

static void run_clone_table_thunk_follows(void *state, const ev_head *head, const unsigned char *payload) {
    run_follows event;
    memcpy(&event, payload, sizeof event);
    run_clone_table_on_follows(state, head, &event);
}

static void run_clone_table_thunk_stored(void *state, const ev_head *head, const unsigned char *payload) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    run_clone_table_on_stored(state, head, &event);
}

static void run_clone_table_thunk_based(void *state, const ev_head *head, const unsigned char *payload) {
    run_clone_based event;
    memcpy(&event, payload, sizeof event);
    run_clone_table_on_based(state, head, &event);
}

static void run_clone_table_thunk_sized(void *state, const ev_head *head, const unsigned char *payload) {
    run_clone_sized event;
    memcpy(&event, payload, sizeof event);
    run_clone_table_on_sized(state, head, &event);
}

static void run_clone_table_thunk_failed(void *state, const ev_head *head, const unsigned char *payload) {
    run_clone_failed event;
    memcpy(&event, payload, sizeof event);
    run_clone_table_on_failed(state, head, &event);
}

static void run_clone_table_thunk_brief_failed(void *state, const ev_head *head, const unsigned char *payload) {
    run_brief_failed event;
    memcpy(&event, payload, sizeof event);
    run_clone_table_on_brief_failed(state, head, &event);
}

static void run_clone_table_thunk_exited(void *state, const ev_head *head, const unsigned char *payload) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_clone_table_on_exited(state, head, &event);
}

static const ev_emit run_clone_wanted_emits[] = {
    {.kind = RUN_CLONE_FAILED, .most = 1, .entry = &run_clone_failed_entry},
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
};

static const ev_emit run_clone_exited_emits[] = {
    {.kind = RUN_CLONE_FAILED, .most = 1, .entry = &run_clone_failed_entry},
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
    {.kind = RUN_CONTAINER_WANTED, .most = 1, .entry = &run_container_wanted_entry},
    {.kind = RUN_CLONE_CHECK, .most = 1, .entry = &run_clone_check_entry},
};

static const ev_emit run_clone_stored_emits[] = {
    {.kind = RUN_CLONE_BASED, .most = 1, .entry = &run_clone_based_entry},
    {.kind = RUN_CLONE_SIZED, .most = 1, .entry = &run_clone_sized_entry},
};

static const ev_emit run_clone_killed_emits[] = {
    {.kind = RUN_CLONE_FAILED, .most = 1, .entry = &run_clone_failed_entry},
};

static const ev_emit run_clone_timed_out_emits[] = {
    {.kind = RUN_CLONE_FAILED, .most = 1, .entry = &run_clone_failed_entry},
};

static const ev_emit run_clone_unknown_emits[] = {
    {.kind = RUN_CLONE_FAILED, .most = 1, .entry = &run_clone_failed_entry},
};

static const ev_emit run_clone_start_refused_emits[] = {
    {.kind = RUN_CLONE_FAILED, .most = 1, .entry = &run_clone_failed_entry},
};

static const ev_emit run_clone_refused_emits[] = {
    {.kind = RUN_CLONE_FAILED, .most = 1, .entry = &run_clone_failed_entry},
};

static const ev_emit run_clone_lost_emits[] = {
    {.kind = RUN_CLONE_FAILED, .most = 1, .entry = &run_clone_failed_entry},
};

static const ev_emit run_clone_stop_emits[] = {
    {.kind = RUN_CLONE_FAILED, .most = 1, .entry = &run_clone_failed_entry},
    {.kind = RUN_PROC_KILL_WANTED, .most = 1, .entry = &proc_kill_wanted_entry},
};

static const ev_emit run_clone_check_emits[] = {
    {.kind = RUN_CLONE_FAILED, .most = 1, .entry = &run_clone_failed_entry},
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
};

static const ev_handler run_clone_handlers[] = {
    {.kind = RUN_CLONE_WANTED, .least = sizeof(run_clone_wanted), .entry = &run_clone_wanted_entry,
     .handle = run_clone_thunk_wanted, .emits = run_clone_wanted_emits,
     .emit_count = sizeof run_clone_wanted_emits / sizeof run_clone_wanted_emits[0]},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .handle = run_clone_thunk_exited, .emits = run_clone_exited_emits,
     .emit_count = sizeof run_clone_exited_emits / sizeof run_clone_exited_emits[0]},
    {.kind = RUN_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry,
     .handle = run_clone_thunk_stored, .emits = run_clone_stored_emits,
     .emit_count = sizeof run_clone_stored_emits / sizeof run_clone_stored_emits[0]},
    {.kind = RUN_PROC_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry,
     .handle = run_clone_thunk_killed, .emits = run_clone_killed_emits,
     .emit_count = sizeof run_clone_killed_emits / sizeof run_clone_killed_emits[0]},
    {.kind = RUN_PROC_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry,
     .handle = run_clone_thunk_timed_out, .emits = run_clone_timed_out_emits,
     .emit_count = sizeof run_clone_timed_out_emits / sizeof run_clone_timed_out_emits[0]},
    {.kind = RUN_PROC_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry,
     .handle = run_clone_thunk_unknown, .emits = run_clone_unknown_emits,
     .emit_count = sizeof run_clone_unknown_emits / sizeof run_clone_unknown_emits[0]},
    {.kind = RUN_PROC_START_REFUSED, .least = sizeof(proc_start_refused), .entry = &proc_start_refused_entry,
     .handle = run_clone_thunk_start_refused, .emits = run_clone_start_refused_emits,
     .emit_count = sizeof run_clone_start_refused_emits / sizeof run_clone_start_refused_emits[0]},
    {.kind = RUN_REFUSED, .least = sizeof(run_refused), .entry = &run_refused_entry,
     .handle = run_clone_thunk_refused, .emits = run_clone_refused_emits,
     .emit_count = sizeof run_clone_refused_emits / sizeof run_clone_refused_emits[0]},
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry,
     .handle = run_clone_thunk_lost, .emits = run_clone_lost_emits,
     .emit_count = sizeof run_clone_lost_emits / sizeof run_clone_lost_emits[0]},
    {.kind = RUN_CONTAINER_STOP, .least = sizeof(run_container_stop), .entry = &run_container_stop_entry,
     .handle = run_clone_thunk_stop, .emits = run_clone_stop_emits,
     .emit_count = sizeof run_clone_stop_emits / sizeof run_clone_stop_emits[0]},
    {.kind = RUN_CLONE_CHECK, .least = sizeof(run_clone_check), .entry = &run_clone_check_entry,
     .handle = run_clone_thunk_check, .emits = run_clone_check_emits,
     .emit_count = sizeof run_clone_check_emits / sizeof run_clone_check_emits[0]},
};

static const ev_fold run_clone_table_folds[] = {
    {.kind = RUN_CLONE_WANTED, .least = sizeof(run_clone_wanted), .entry = &run_clone_wanted_entry,
     .fold = run_clone_table_thunk_wanted},
    {.kind = RUN_FOLLOWS, .least = sizeof(run_follows), .entry = &run_follows_entry,
     .fold = run_clone_table_thunk_follows},
    {.kind = RUN_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry,
     .fold = run_clone_table_thunk_stored},
    {.kind = RUN_CLONE_BASED, .least = sizeof(run_clone_based), .entry = &run_clone_based_entry,
     .fold = run_clone_table_thunk_based},
    {.kind = RUN_CLONE_SIZED, .least = sizeof(run_clone_sized), .entry = &run_clone_sized_entry,
     .fold = run_clone_table_thunk_sized},
    {.kind = RUN_CLONE_FAILED, .least = sizeof(run_clone_failed), .entry = &run_clone_failed_entry,
     .fold = run_clone_table_thunk_failed},
    {.kind = RUN_BRIEF_FAILED, .least = sizeof(run_brief_failed), .entry = &run_brief_failed_entry,
     .fold = run_clone_table_thunk_brief_failed},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .fold = run_clone_table_thunk_exited},
};

static const ev_selector run_clone_selectors[] = {
    {.name = "run.clone", .offset = offsetof(run_clone_state, table), .bytes = sizeof(run_clone_table),
     .folds = run_clone_table_folds, .fold_count = sizeof run_clone_table_folds / sizeof run_clone_table_folds[0]},
};

static const ev_read run_clone_reads[] = {
    {.selector = "run.clone", .bytes = sizeof(run_clone_table)},
    {.selector = "run.table", .bytes = sizeof(run_table)},
};

const ev_module run_clone_module = {
    .name = "run.clone",
    .handlers = run_clone_handlers,
    .handler_count = sizeof run_clone_handlers / sizeof run_clone_handlers[0],
    .reads = run_clone_reads,
    .read_count = sizeof run_clone_reads / sizeof run_clone_reads[0],
    .selectors = run_clone_selectors,
    .selector_count = sizeof run_clone_selectors / sizeof run_clone_selectors[0],
    .state_bytes = sizeof(run_clone_state),
    .scratch_bytes = RUN_CLONE_SCRATCH_BYTES,
};

const run_clone_table *run_clone_read_clones(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_clone_table));
}

const run_table *run_clone_read_runs(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(run_table));
}

unsigned char *run_clone_emit_wanted(ev_out *out, const run_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_WANTED, RUN_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool run_clone_emit_failed(ev_out *out, const run_clone_failed *event) {
    unsigned char *payload = ev_reserve(out, RUN_CLONE_FAILED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_clone_emit_based(ev_out *out, const run_clone_based *event) {
    unsigned char *payload = ev_reserve(out, RUN_CLONE_BASED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_clone_emit_sized(ev_out *out, const run_clone_sized *event) {
    unsigned char *payload = ev_reserve(out, RUN_CLONE_SIZED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_clone_emit_container(ev_out *out, const run_container_wanted *event) {
    unsigned char *payload = ev_reserve(out, RUN_CONTAINER_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_clone_emit_kill(ev_out *out, const proc_kill_wanted *event) {
    unsigned char *payload = ev_reserve(out, RUN_PROC_KILL_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_clone_emit_check(ev_out *out, const run_clone_check *event) {
    unsigned char *payload = ev_reserve(out, RUN_CLONE_CHECK, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
