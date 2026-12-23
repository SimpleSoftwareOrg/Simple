#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_disk/src/run_disk_glue.h"

static void run_disk_thunk_watch(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_disk_watch event;
    memcpy(&event, payload, sizeof event);
    run_disk_on_watch(view, head, &event, out);
}

static void run_disk_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    run_disk_on_tick(view, head, &event, out);
}

static void run_disk_thunk_stored(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    run_disk_on_stored(view, head, &event, out);
}

static void run_disk_thunk_exited(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_disk_on_exited(view, head, &event, out);
}

static void run_disk_thunk_killed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    run_disk_on_killed(view, head, &event, out);
}

static void run_disk_thunk_timed_out(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    run_disk_on_timed_out(view, head, &event, out);
}

static void run_disk_thunk_unknown(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    run_disk_on_unknown(view, head, &event, out);
}

static void run_disk_thunk_start_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                         ev_out *out) {
    proc_start_refused event;
    memcpy(&event, payload, sizeof event);
    run_disk_on_start_refused(view, head, &event, out);
}

static void run_disk_thunk_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_refused event;
    memcpy(&event, payload, sizeof event);
    run_disk_on_refused(view, head, &event, out);
}

static void run_disk_thunk_lost(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_lost event;
    memcpy(&event, payload, sizeof event);
    run_disk_on_lost(view, head, &event, out);
}

static void run_disk_thunk_boot(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    run_disk_on_boot(view, head, &event, out);
}

static void run_disk_state_thunk_watch(void *state, const ev_head *head, const unsigned char *payload) {
    run_disk_watch event;
    memcpy(&event, payload, sizeof event);
    run_disk_state_on_watch(state, head, &event);
}

static void run_disk_state_thunk_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    run_wanted event;
    memcpy(&event, payload, sizeof event);
    run_disk_state_on_wanted(state, head, &event);
}

static void run_disk_state_thunk_free(void *state, const ev_head *head, const unsigned char *payload) {
    run_disk_free event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    run_disk_state_on_free(state, head, &event, tail);
}

static void run_disk_state_thunk_size(void *state, const ev_head *head, const unsigned char *payload) {
    run_disk_size event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    run_disk_state_on_size(state, head, &event, tail);
}

static void run_disk_state_thunk_same(void *state, const ev_head *head, const unsigned char *payload) {
    run_disk_same event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    run_disk_state_on_same(state, head, &event, tail);
}

static void run_disk_state_thunk_exited(void *state, const ev_head *head, const unsigned char *payload) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_disk_state_on_exited(state, head, &event);
}

static void run_disk_state_thunk_killed(void *state, const ev_head *head, const unsigned char *payload) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    run_disk_state_on_killed(state, head, &event);
}

static void run_disk_state_thunk_timed_out(void *state, const ev_head *head, const unsigned char *payload) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    run_disk_state_on_timed_out(state, head, &event);
}

static void run_disk_state_thunk_unknown(void *state, const ev_head *head, const unsigned char *payload) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    run_disk_state_on_unknown(state, head, &event);
}

static void run_disk_state_thunk_start_refused(void *state, const ev_head *head, const unsigned char *payload) {
    proc_start_refused event;
    memcpy(&event, payload, sizeof event);
    run_disk_state_on_start_refused(state, head, &event);
}

static void run_disk_state_thunk_refused(void *state, const ev_head *head, const unsigned char *payload) {
    run_refused event;
    memcpy(&event, payload, sizeof event);
    run_disk_state_on_refused(state, head, &event);
}

static void run_disk_state_thunk_lost(void *state, const ev_head *head, const unsigned char *payload) {
    run_lost event;
    memcpy(&event, payload, sizeof event);
    run_disk_state_on_lost(state, head, &event);
}

static void run_disk_state_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    run_disk_state_on_tick(state, head, &event);
}

static void run_disk_state_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    run_disk_state_on_wake(state, head, &event);
}

static void run_disk_state_thunk_boot(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    run_disk_state_on_boot(state, head, &event);
}

static const ev_emit run_disk_wake_emits[] = {
    {.kind = RUN_CLOCK_WAKE, .most = 1u, .entry = &clock_wake_entry},
};

static const ev_emit run_disk_tick_emits[] = {
    {.kind = RUN_WANTED, .most = 1u, .entry = &run_wanted_entry},
    {.kind = RUN_CLOCK_WAKE, .most = 1u, .entry = &clock_wake_entry},
};

static const ev_emit run_disk_stored_emits[] = {
    {.kind = RUN_DISK_FREE, .most = RUN_DISK_FREE_MOST, .entry = &run_disk_free_entry},
    {.kind = RUN_DISK_SIZE, .most = RUN_DISK_SIZE_MOST, .entry = &run_disk_size_entry},
    {.kind = RUN_DISK_SAME, .most = RUN_DISK_SAME_MOST, .entry = &run_disk_same_entry},
};

static const ev_handler run_disk_handlers[] = {
    {.kind = RUN_DISK_WATCH, .least = sizeof(run_disk_watch), .entry = &run_disk_watch_entry,
     .handle = run_disk_thunk_watch, .emits = run_disk_wake_emits,
     .emit_count = sizeof run_disk_wake_emits / sizeof run_disk_wake_emits[0]},
    {.kind = RUN_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = run_disk_thunk_tick, .emits = run_disk_tick_emits,
     .emit_count = sizeof run_disk_tick_emits / sizeof run_disk_tick_emits[0]},
    {.kind = RUN_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry,
     .handle = run_disk_thunk_stored, .emits = run_disk_stored_emits,
     .emit_count = sizeof run_disk_stored_emits / sizeof run_disk_stored_emits[0]},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .handle = run_disk_thunk_exited, .emits = run_disk_wake_emits,
     .emit_count = sizeof run_disk_wake_emits / sizeof run_disk_wake_emits[0]},
    {.kind = RUN_PROC_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry,
     .handle = run_disk_thunk_killed, .emits = run_disk_wake_emits,
     .emit_count = sizeof run_disk_wake_emits / sizeof run_disk_wake_emits[0]},
    {.kind = RUN_PROC_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry,
     .handle = run_disk_thunk_timed_out, .emits = run_disk_wake_emits,
     .emit_count = sizeof run_disk_wake_emits / sizeof run_disk_wake_emits[0]},
    {.kind = RUN_PROC_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry,
     .handle = run_disk_thunk_unknown, .emits = run_disk_wake_emits,
     .emit_count = sizeof run_disk_wake_emits / sizeof run_disk_wake_emits[0]},
    {.kind = RUN_PROC_START_REFUSED, .least = sizeof(proc_start_refused), .entry = &proc_start_refused_entry,
     .handle = run_disk_thunk_start_refused, .emits = run_disk_wake_emits,
     .emit_count = sizeof run_disk_wake_emits / sizeof run_disk_wake_emits[0]},
    {.kind = RUN_REFUSED, .least = sizeof(run_refused), .entry = &run_refused_entry,
     .handle = run_disk_thunk_refused, .emits = run_disk_wake_emits,
     .emit_count = sizeof run_disk_wake_emits / sizeof run_disk_wake_emits[0]},
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry,
     .handle = run_disk_thunk_lost, .emits = run_disk_wake_emits,
     .emit_count = sizeof run_disk_wake_emits / sizeof run_disk_wake_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = run_disk_thunk_boot, .emits = run_disk_wake_emits,
     .emit_count = sizeof run_disk_wake_emits / sizeof run_disk_wake_emits[0]},
};

static const ev_fold run_disk_state_folds[] = {
    {.kind = RUN_DISK_WATCH, .least = sizeof(run_disk_watch), .entry = &run_disk_watch_entry,
     .fold = run_disk_state_thunk_watch},
    {.kind = RUN_WANTED, .least = sizeof(run_wanted), .entry = &run_wanted_entry,
     .fold = run_disk_state_thunk_wanted},
    {.kind = RUN_DISK_FREE, .least = sizeof(run_disk_free), .entry = &run_disk_free_entry,
     .fold = run_disk_state_thunk_free},
    {.kind = RUN_DISK_SIZE, .least = sizeof(run_disk_size), .entry = &run_disk_size_entry,
     .fold = run_disk_state_thunk_size},
    {.kind = RUN_DISK_SAME, .least = sizeof(run_disk_same), .entry = &run_disk_same_entry,
     .fold = run_disk_state_thunk_same},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .fold = run_disk_state_thunk_exited},
    {.kind = RUN_PROC_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry,
     .fold = run_disk_state_thunk_killed},
    {.kind = RUN_PROC_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry,
     .fold = run_disk_state_thunk_timed_out},
    {.kind = RUN_PROC_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry,
     .fold = run_disk_state_thunk_unknown},
    {.kind = RUN_PROC_START_REFUSED, .least = sizeof(proc_start_refused), .entry = &proc_start_refused_entry,
     .fold = run_disk_state_thunk_start_refused},
    {.kind = RUN_REFUSED, .least = sizeof(run_refused), .entry = &run_refused_entry,
     .fold = run_disk_state_thunk_refused},
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry,
     .fold = run_disk_state_thunk_lost},
    {.kind = RUN_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = run_disk_state_thunk_tick},
    {.kind = RUN_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = run_disk_state_thunk_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = run_disk_state_thunk_boot},
};

static const ev_selector run_disk_selectors[] = {
    {.name = "run.disk", .offset = 0u, .bytes = sizeof(run_disk_state),
     .folds = run_disk_state_folds, .fold_count = sizeof run_disk_state_folds / sizeof run_disk_state_folds[0]},
};

static const ev_read run_disk_reads[] = {
    {.selector = "run.disk", .bytes = sizeof(run_disk_state)},
    {.selector = "run.ledger", .bytes = sizeof(run_ledger_book)},
};

const ev_module run_disk_module = {
    .name = "run.disk",
    .handlers = run_disk_handlers,
    .handler_count = sizeof run_disk_handlers / sizeof run_disk_handlers[0],
    .reads = run_disk_reads,
    .read_count = sizeof run_disk_reads / sizeof run_disk_reads[0],
    .selectors = run_disk_selectors,
    .selector_count = sizeof run_disk_selectors / sizeof run_disk_selectors[0],
    .state_bytes = sizeof(run_disk_state),
    .scratch_bytes = sizeof(run_disk_scratch),
};

const run_disk_state *run_disk_read_state(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_disk_state));
}

const run_ledger_book *run_disk_read_ledger(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(run_ledger_book));
}

unsigned char *run_disk_emit_wanted(ev_out *out, const run_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_WANTED, RUN_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *run_disk_emit_free(ev_out *out, const run_disk_free *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_DISK_FREE, RUN_DISK_FREE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *run_disk_emit_size(ev_out *out, const run_disk_size *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_DISK_SIZE, RUN_DISK_SIZE_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *run_disk_emit_same(ev_out *out, const run_disk_same *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_DISK_SAME, RUN_DISK_SAME_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
