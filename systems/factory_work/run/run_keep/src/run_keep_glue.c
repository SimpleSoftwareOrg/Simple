#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_keep/src/run_keep_internal.h"

static void run_keep_thunk_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_wanted event;
    memcpy(&event, payload, sizeof event);
    run_keep_on_wanted(view, head, &event, out);
}

static void run_keep_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    run_keep_on_tick(view, head, &event, out);
}

static void run_keep_thunk_boot(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    run_keep_on_boot(view, head, &event, out);
}

static void run_keep_table_thunk_start(void *state, const ev_head *head, const unsigned char *payload) {
    proc_start_wanted event;
    memcpy(&event, payload, sizeof event);
    run_keep_table_on_start(state, head, &event);
}

static void run_keep_table_thunk_refused(void *state, const ev_head *head, const unsigned char *payload) {
    run_refused event;
    memcpy(&event, payload, sizeof event);
    run_keep_table_on_refused(state, head, &event);
}

static void run_keep_table_thunk_project(void *state, const ev_head *head, const unsigned char *payload) {
    run_project_set event;
    memcpy(&event, payload, sizeof event);
    run_keep_table_on_project(state, head, &event);
}

static void run_keep_table_thunk_lost(void *state, const ev_head *head, const unsigned char *payload) {
    run_lost event;
    memcpy(&event, payload, sizeof event);
    run_keep_table_on_lost(state, head, &event);
}

static void run_keep_table_thunk_kill(void *state, const ev_head *head, const unsigned char *payload) {
    proc_kill_wanted event;
    memcpy(&event, payload, sizeof event);
    run_keep_table_on_kill(state, head, &event);
}

static void run_keep_table_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    proc_started event;
    memcpy(&event, payload, sizeof event);
    run_keep_table_on_started(state, head, &event);
}

static void run_keep_table_thunk_output(void *state, const ev_head *head, const unsigned char *payload) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    run_keep_table_on_output(state, head, &event);
}

static void run_keep_table_thunk_exited(void *state, const ev_head *head, const unsigned char *payload) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_keep_table_on_exited(state, head, &event);
}

static void run_keep_table_thunk_killed(void *state, const ev_head *head, const unsigned char *payload) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    run_keep_table_on_killed(state, head, &event);
}

static void run_keep_table_thunk_timed_out(void *state, const ev_head *head, const unsigned char *payload) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    run_keep_table_on_timed_out(state, head, &event);
}

static void run_keep_table_thunk_unknown(void *state, const ev_head *head, const unsigned char *payload) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    run_keep_table_on_unknown(state, head, &event);
}

static void run_keep_table_thunk_start_refused(void *state, const ev_head *head, const unsigned char *payload) {
    proc_start_refused event;
    memcpy(&event, payload, sizeof event);
    run_keep_table_on_start_refused(state, head, &event);
}

static void run_keep_table_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    run_keep_table_on_tick(state, head, &event);
}

static void run_keep_table_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    run_keep_table_on_wake(state, head, &event);
}

static void run_keep_table_thunk_boot(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    run_keep_table_on_boot(state, head, &event);
}

static const ev_emit run_keep_wanted_emits[] = {
    {.kind = RUN_PROC_START_WANTED, .most = 1, .entry = &proc_start_wanted_entry},
    {.kind = RUN_REFUSED, .most = 1, .entry = &run_refused_entry},
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_keep_tick_emits[] = {
    {.kind = RUN_PROC_KILL_WANTED, .most = RUN_KEEP_TICK_MAX, .entry = &proc_kill_wanted_entry},
    {.kind = RUN_LOST, .most = RUN_KEEP_TICK_MAX, .entry = &run_lost_entry},
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_keep_boot_emits[] = {
    {.kind = RUN_LOST, .most = RUN_KEEP_LOSS_MAX, .entry = &run_lost_entry},
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler run_keep_handlers[] = {
    {.kind = RUN_WANTED, .least = sizeof(run_wanted), .entry = &run_wanted_entry, .handle = run_keep_thunk_wanted,
     .emits = run_keep_wanted_emits, .emit_count = sizeof run_keep_wanted_emits / sizeof run_keep_wanted_emits[0]},
    {.kind = RUN_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = run_keep_thunk_tick,
     .emits = run_keep_tick_emits, .emit_count = sizeof run_keep_tick_emits / sizeof run_keep_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = run_keep_thunk_boot, .emits = run_keep_boot_emits,
     .emit_count = sizeof run_keep_boot_emits / sizeof run_keep_boot_emits[0]},
};

static const ev_fold run_keep_table_folds[] = {
    {.kind = RUN_REFUSED, .least = sizeof(run_refused), .entry = &run_refused_entry,
     .fold = run_keep_table_thunk_refused},
    {.kind = RUN_PROJECT_SET, .least = sizeof(run_project_set), .entry = &run_project_set_entry,
     .fold = run_keep_table_thunk_project},
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry, .fold = run_keep_table_thunk_lost},
    {.kind = RUN_PROC_START_WANTED, .least = sizeof(proc_start_wanted), .entry = &proc_start_wanted_entry,
     .fold = run_keep_table_thunk_start},
    {.kind = RUN_PROC_STARTED, .least = sizeof(proc_started), .entry = &proc_started_entry,
     .fold = run_keep_table_thunk_started},
    {.kind = RUN_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry,
     .fold = run_keep_table_thunk_output},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .fold = run_keep_table_thunk_exited},
    {.kind = RUN_PROC_KILL_WANTED, .least = sizeof(proc_kill_wanted), .entry = &proc_kill_wanted_entry,
     .fold = run_keep_table_thunk_kill},
    {.kind = RUN_PROC_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry,
     .fold = run_keep_table_thunk_killed},
    {.kind = RUN_PROC_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry,
     .fold = run_keep_table_thunk_timed_out},
    {.kind = RUN_PROC_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry,
     .fold = run_keep_table_thunk_unknown},
    {.kind = RUN_PROC_START_REFUSED, .least = sizeof(proc_start_refused), .entry = &proc_start_refused_entry,
     .fold = run_keep_table_thunk_start_refused},
    {.kind = RUN_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = run_keep_table_thunk_tick},
    {.kind = RUN_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = run_keep_table_thunk_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = run_keep_table_thunk_boot},
};

static const ev_selector run_keep_selectors[] = {
    {.name = "run.table", .offset = offsetof(run_keep_state, table), .bytes = sizeof(run_table),
     .folds = run_keep_table_folds, .fold_count = sizeof run_keep_table_folds / sizeof run_keep_table_folds[0]},
};

static const ev_read run_keep_reads[] = {
    {.selector = "run.table", .bytes = sizeof(run_table)},
};

const ev_module run_keep_module = {
    .name = "run.keep",
    .handlers = run_keep_handlers,
    .handler_count = sizeof run_keep_handlers / sizeof run_keep_handlers[0],
    .reads = run_keep_reads,
    .read_count = sizeof run_keep_reads / sizeof run_keep_reads[0],
    .selectors = run_keep_selectors,
    .selector_count = sizeof run_keep_selectors / sizeof run_keep_selectors[0],
    .state_bytes = sizeof(run_keep_state),
    .scratch_bytes = RUN_KEEP_SCRATCH_BYTES,
};

const run_table *run_keep_read_table(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_table));
}

unsigned char *run_keep_emit_start(ev_out *out, const proc_start_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_PROC_START_WANTED, PROC_START_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool run_keep_emit_refused(ev_out *out, const run_refused *event) {
    unsigned char *payload = ev_reserve(out, RUN_REFUSED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_keep_emit_lost(ev_out *out, const run_lost *event) {
    unsigned char *payload = ev_reserve(out, RUN_LOST, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_keep_emit_kill(ev_out *out, const proc_kill_wanted *event) {
    unsigned char *payload = ev_reserve(out, RUN_PROC_KILL_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
