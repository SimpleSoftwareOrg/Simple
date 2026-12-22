#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_pull/src/run_pull_glue.h"

static void run_pull_thunk_published(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_published event;
    memcpy(&event, payload, sizeof event);
    run_pull_on_published(view, head, &event, out);
}

static void run_pull_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    run_pull_on_tick(view, head, &event, out);
}

static void run_pull_thunk_stored(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    run_pull_on_stored(view, head, &event, out);
}

static void run_pull_thunk_exited(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_pull_on_exited(view, head, &event, out);
}

static void run_pull_thunk_killed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    run_pull_on_killed(view, head, &event, out);
}

static void run_pull_thunk_timed_out(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    run_pull_on_timed_out(view, head, &event, out);
}

static void run_pull_thunk_unknown(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    run_pull_on_unknown(view, head, &event, out);
}

static void run_pull_thunk_start_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                         ev_out *out) {
    proc_start_refused event;
    memcpy(&event, payload, sizeof event);
    run_pull_on_start_refused(view, head, &event, out);
}

static void run_pull_thunk_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_refused event;
    memcpy(&event, payload, sizeof event);
    run_pull_on_refused(view, head, &event, out);
}

static void run_pull_thunk_lost(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_lost event;
    memcpy(&event, payload, sizeof event);
    run_pull_on_lost(view, head, &event, out);
}

static void run_pull_thunk_boot(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    run_pull_on_boot(view, head, &event, out);
}

static void run_pull_table_thunk_published(void *state, const ev_head *head, const unsigned char *payload) {
    run_published event;
    memcpy(&event, payload, sizeof event);
    run_pull_table_on_published(state, head, &event);
}

static void run_pull_table_thunk_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    run_wanted event;
    memcpy(&event, payload, sizeof event);
    run_pull_table_on_wanted(state, head, &event);
}

static void run_pull_table_thunk_seen(void *state, const ev_head *head, const unsigned char *payload) {
    run_pull_seen event;
    memcpy(&event, payload, sizeof event);
    run_pull_table_on_seen(state, head, &event);
}

static void run_pull_table_thunk_merge(void *state, const ev_head *head, const unsigned char *payload) {
    run_pull_merge event;
    memcpy(&event, payload, sizeof event);
    run_pull_table_on_merge(state, head, &event);
}

static void run_pull_table_thunk_exited(void *state, const ev_head *head, const unsigned char *payload) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_pull_table_on_exited(state, head, &event);
}

static void run_pull_table_thunk_killed(void *state, const ev_head *head, const unsigned char *payload) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    run_pull_table_on_killed(state, head, &event);
}

static void run_pull_table_thunk_timed_out(void *state, const ev_head *head, const unsigned char *payload) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    run_pull_table_on_timed_out(state, head, &event);
}

static void run_pull_table_thunk_unknown(void *state, const ev_head *head, const unsigned char *payload) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    run_pull_table_on_unknown(state, head, &event);
}

static void run_pull_table_thunk_start_refused(void *state, const ev_head *head, const unsigned char *payload) {
    proc_start_refused event;
    memcpy(&event, payload, sizeof event);
    run_pull_table_on_start_refused(state, head, &event);
}

static void run_pull_table_thunk_refused(void *state, const ev_head *head, const unsigned char *payload) {
    run_refused event;
    memcpy(&event, payload, sizeof event);
    run_pull_table_on_refused(state, head, &event);
}

static void run_pull_table_thunk_lost(void *state, const ev_head *head, const unsigned char *payload) {
    run_lost event;
    memcpy(&event, payload, sizeof event);
    run_pull_table_on_lost(state, head, &event);
}

static void run_pull_table_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    run_pull_table_on_tick(state, head, &event);
}

static void run_pull_table_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    run_pull_table_on_wake(state, head, &event);
}

static void run_pull_table_thunk_boot(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    run_pull_table_on_boot(state, head, &event);
}

static const ev_emit run_pull_wake_emits[] = {
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_pull_tick_emits[] = {
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_pull_stored_emits[] = {
    {.kind = RUN_PULL_SEEN, .most = 1, .entry = &run_pull_seen_entry},
    {.kind = RUN_PULL_MERGE, .most = 1, .entry = &run_pull_merge_entry},
};

static const ev_handler run_pull_handlers[] = {
    {.kind = RUN_PUBLISHED, .least = sizeof(run_published), .entry = &run_published_entry,
     .handle = run_pull_thunk_published, .emits = run_pull_wake_emits,
     .emit_count = sizeof run_pull_wake_emits / sizeof run_pull_wake_emits[0]},
    {.kind = RUN_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = run_pull_thunk_tick, .emits = run_pull_tick_emits,
     .emit_count = sizeof run_pull_tick_emits / sizeof run_pull_tick_emits[0]},
    {.kind = RUN_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry,
     .handle = run_pull_thunk_stored, .emits = run_pull_stored_emits,
     .emit_count = sizeof run_pull_stored_emits / sizeof run_pull_stored_emits[0]},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .handle = run_pull_thunk_exited, .emits = run_pull_wake_emits,
     .emit_count = sizeof run_pull_wake_emits / sizeof run_pull_wake_emits[0]},
    {.kind = RUN_PROC_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry,
     .handle = run_pull_thunk_killed, .emits = run_pull_wake_emits,
     .emit_count = sizeof run_pull_wake_emits / sizeof run_pull_wake_emits[0]},
    {.kind = RUN_PROC_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry,
     .handle = run_pull_thunk_timed_out, .emits = run_pull_wake_emits,
     .emit_count = sizeof run_pull_wake_emits / sizeof run_pull_wake_emits[0]},
    {.kind = RUN_PROC_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry,
     .handle = run_pull_thunk_unknown, .emits = run_pull_wake_emits,
     .emit_count = sizeof run_pull_wake_emits / sizeof run_pull_wake_emits[0]},
    {.kind = RUN_PROC_START_REFUSED, .least = sizeof(proc_start_refused), .entry = &proc_start_refused_entry,
     .handle = run_pull_thunk_start_refused, .emits = run_pull_wake_emits,
     .emit_count = sizeof run_pull_wake_emits / sizeof run_pull_wake_emits[0]},
    {.kind = RUN_REFUSED, .least = sizeof(run_refused), .entry = &run_refused_entry,
     .handle = run_pull_thunk_refused, .emits = run_pull_wake_emits,
     .emit_count = sizeof run_pull_wake_emits / sizeof run_pull_wake_emits[0]},
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry,
     .handle = run_pull_thunk_lost, .emits = run_pull_wake_emits,
     .emit_count = sizeof run_pull_wake_emits / sizeof run_pull_wake_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = run_pull_thunk_boot, .emits = run_pull_wake_emits,
     .emit_count = sizeof run_pull_wake_emits / sizeof run_pull_wake_emits[0]},
};

static const ev_fold run_pull_table_folds[] = {
    {.kind = RUN_PUBLISHED, .least = sizeof(run_published), .entry = &run_published_entry,
     .fold = run_pull_table_thunk_published},
    {.kind = RUN_WANTED, .least = sizeof(run_wanted), .entry = &run_wanted_entry,
     .fold = run_pull_table_thunk_wanted},
    {.kind = RUN_PULL_SEEN, .least = sizeof(run_pull_seen), .entry = &run_pull_seen_entry,
     .fold = run_pull_table_thunk_seen},
    {.kind = RUN_PULL_MERGE, .least = sizeof(run_pull_merge), .entry = &run_pull_merge_entry,
     .fold = run_pull_table_thunk_merge},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .fold = run_pull_table_thunk_exited},
    {.kind = RUN_PROC_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry,
     .fold = run_pull_table_thunk_killed},
    {.kind = RUN_PROC_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry,
     .fold = run_pull_table_thunk_timed_out},
    {.kind = RUN_PROC_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry,
     .fold = run_pull_table_thunk_unknown},
    {.kind = RUN_PROC_START_REFUSED, .least = sizeof(proc_start_refused), .entry = &proc_start_refused_entry,
     .fold = run_pull_table_thunk_start_refused},
    {.kind = RUN_REFUSED, .least = sizeof(run_refused), .entry = &run_refused_entry,
     .fold = run_pull_table_thunk_refused},
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry,
     .fold = run_pull_table_thunk_lost},
    {.kind = RUN_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = run_pull_table_thunk_tick},
    {.kind = RUN_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = run_pull_table_thunk_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = run_pull_table_thunk_boot},
};

static const ev_selector run_pull_selectors[] = {
    {.name = "run.pull", .offset = offsetof(run_pull_state, table), .bytes = sizeof(run_pull_table),
     .folds = run_pull_table_folds, .fold_count = sizeof run_pull_table_folds / sizeof run_pull_table_folds[0]},
};

static const ev_read run_pull_reads[] = {
    {.selector = "run.pull", .bytes = sizeof(run_pull_table)},
};

const ev_module run_pull_module = {
    .name = "run.pull",
    .handlers = run_pull_handlers,
    .handler_count = sizeof run_pull_handlers / sizeof run_pull_handlers[0],
    .reads = run_pull_reads,
    .read_count = sizeof run_pull_reads / sizeof run_pull_reads[0],
    .selectors = run_pull_selectors,
    .selector_count = sizeof run_pull_selectors / sizeof run_pull_selectors[0],
    .state_bytes = sizeof(run_pull_state),
    .scratch_bytes = sizeof(run_pull_table),
};

const run_pull_table *run_pull_read_table(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_pull_table));
}

unsigned char *run_pull_emit_wanted(ev_out *out, const run_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_WANTED, RUN_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool run_pull_emit_seen(ev_out *out, const run_pull_seen *event) {
    unsigned char *payload = ev_reserve(out, RUN_PULL_SEEN, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_pull_emit_merge(ev_out *out, const run_pull_merge *event) {
    unsigned char *payload = ev_reserve(out, RUN_PULL_MERGE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
