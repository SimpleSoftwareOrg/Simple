#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_screen/src/run_screen_glue.h"

static void run_screen_thunk_pressed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_screen_pressed event;
    memcpy(&event, payload, sizeof event);
    run_screen_on_pressed(view, head, &event, out);
}

static void run_screen_thunk_stored(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    run_screen_on_stored(view, head, &event, out);
}

static void run_screen_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    run_screen_on_tick(view, head, &event, out);
}

static void run_screen_thunk_boot(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    run_screen_on_boot(view, head, &event, out);
}

static void run_screen_view_thunk_pressed(void *state, const ev_head *head, const unsigned char *payload) {
    run_screen_pressed event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_pressed(state, head, &event);
}

static void run_screen_view_thunk_started(void *state, const ev_head *head, const unsigned char *payload) {
    proc_started event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_started(state, head, &event);
}

static void run_screen_view_thunk_exited(void *state, const ev_head *head, const unsigned char *payload) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_exited(state, head, &event);
}

static void run_screen_view_thunk_killed(void *state, const ev_head *head, const unsigned char *payload) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_killed(state, head, &event);
}

static void run_screen_view_thunk_timed_out(void *state, const ev_head *head, const unsigned char *payload) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_timed_out(state, head, &event);
}

static void run_screen_view_thunk_unknown(void *state, const ev_head *head, const unsigned char *payload) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_unknown(state, head, &event);
}

static void run_screen_view_thunk_start_refused(void *state, const ev_head *head, const unsigned char *payload) {
    proc_start_refused event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_start_refused(state, head, &event);
}

static void run_screen_view_thunk_refused(void *state, const ev_head *head, const unsigned char *payload) {
    run_refused event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_refused(state, head, &event);
}

static void run_screen_view_thunk_lost(void *state, const ev_head *head, const unsigned char *payload) {
    run_lost event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_lost(state, head, &event);
}

static void run_screen_view_thunk_briefed(void *state, const ev_head *head, const unsigned char *payload) {
    run_brief_ready event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_briefed(state, head, &event);
}

static void run_screen_view_thunk_brief_failed(void *state, const ev_head *head, const unsigned char *payload) {
    run_brief_failed event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_brief_failed(state, head, &event);
}

static void run_screen_view_thunk_clone_failed(void *state, const ev_head *head, const unsigned char *payload) {
    run_clone_failed event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_clone_failed(state, head, &event);
}

static void run_screen_view_thunk_window(void *state, const ev_head *head, const unsigned char *payload) {
    run_output_window event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    run_screen_view_on_window(state, head, &event, tail);
}

static void run_screen_view_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_tick(state, head, &event);
}

static void run_screen_view_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_wake(state, head, &event);
}

static void run_screen_view_thunk_boot(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_boot(state, head, &event);
}

static const ev_emit run_screen_pressed_emits[] = {
    {.kind = RUN_BRIEF_WANTED, .most = 1, .entry = &run_brief_wanted_entry},
    {.kind = RUN_CONTAINER_STOP, .most = 1, .entry = &run_container_stop_entry},
};

static const ev_emit run_screen_stored_emits[] = {
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_screen_tick_emits[] = {
    {.kind = RUN_OUTPUT_WANTED, .most = 1, .entry = &run_output_wanted_entry},
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_screen_boot_emits[] = {
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler run_screen_handlers[] = {
    {.kind = RUN_SCREEN_PRESSED, .least = sizeof(run_screen_pressed), .entry = &run_screen_pressed_entry,
     .handle = run_screen_thunk_pressed, .emits = run_screen_pressed_emits,
     .emit_count = sizeof run_screen_pressed_emits / sizeof run_screen_pressed_emits[0]},
    {.kind = RUN_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry,
     .handle = run_screen_thunk_stored, .emits = run_screen_stored_emits,
     .emit_count = sizeof run_screen_stored_emits / sizeof run_screen_stored_emits[0]},
    {.kind = RUN_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = run_screen_thunk_tick, .emits = run_screen_tick_emits,
     .emit_count = sizeof run_screen_tick_emits / sizeof run_screen_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = run_screen_thunk_boot, .emits = run_screen_boot_emits,
     .emit_count = sizeof run_screen_boot_emits / sizeof run_screen_boot_emits[0]},
};

static const ev_fold run_screen_view_folds[] = {
    {.kind = RUN_SCREEN_PRESSED, .least = sizeof(run_screen_pressed), .entry = &run_screen_pressed_entry,
     .fold = run_screen_view_thunk_pressed},
    {.kind = RUN_PROC_STARTED, .least = sizeof(proc_started), .entry = &proc_started_entry,
     .fold = run_screen_view_thunk_started},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .fold = run_screen_view_thunk_exited},
    {.kind = RUN_PROC_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry,
     .fold = run_screen_view_thunk_killed},
    {.kind = RUN_PROC_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry,
     .fold = run_screen_view_thunk_timed_out},
    {.kind = RUN_PROC_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry,
     .fold = run_screen_view_thunk_unknown},
    {.kind = RUN_PROC_START_REFUSED, .least = sizeof(proc_start_refused), .entry = &proc_start_refused_entry,
     .fold = run_screen_view_thunk_start_refused},
    {.kind = RUN_REFUSED, .least = sizeof(run_refused), .entry = &run_refused_entry,
     .fold = run_screen_view_thunk_refused},
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry, .fold = run_screen_view_thunk_lost},
    {.kind = RUN_BRIEF_READY, .least = sizeof(run_brief_ready), .entry = &run_brief_ready_entry,
     .fold = run_screen_view_thunk_briefed},
    {.kind = RUN_BRIEF_FAILED, .least = sizeof(run_brief_failed), .entry = &run_brief_failed_entry,
     .fold = run_screen_view_thunk_brief_failed},
    {.kind = RUN_CLONE_FAILED, .least = sizeof(run_clone_failed), .entry = &run_clone_failed_entry,
     .fold = run_screen_view_thunk_clone_failed},
    {.kind = RUN_OUTPUT_WINDOW, .least = sizeof(run_output_window), .entry = &run_output_window_entry,
     .fold = run_screen_view_thunk_window},
    {.kind = RUN_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = run_screen_view_thunk_tick},
    {.kind = RUN_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = run_screen_view_thunk_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = run_screen_view_thunk_boot},
};

static const ev_selector run_screen_selectors[] = {
    {.name = "run.screen", .offset = offsetof(run_screen_state, view), .bytes = sizeof(run_view),
     .folds = run_screen_view_folds, .fold_count = sizeof run_screen_view_folds / sizeof run_screen_view_folds[0]},
};

static const ev_read run_screen_reads[] = {
    {.selector = "run.screen", .bytes = sizeof(run_view)},
    {.selector = "run.output", .bytes = sizeof(run_output_index)},
};

const ev_module run_screen_module = {
    .name = "run.screen",
    .handlers = run_screen_handlers,
    .handler_count = sizeof run_screen_handlers / sizeof run_screen_handlers[0],
    .reads = run_screen_reads,
    .read_count = sizeof run_screen_reads / sizeof run_screen_reads[0],
    .selectors = run_screen_selectors,
    .selector_count = sizeof run_screen_selectors / sizeof run_screen_selectors[0],
    .state_bytes = sizeof(run_screen_state),
};

const run_view *run_screen_read_view(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_view));
}

const run_output_index *run_screen_read_outputs(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(run_output_index));
}

bool run_screen_emit_wanted(ev_out *out, const run_brief_wanted *event) {
    unsigned char *payload = ev_reserve(out, RUN_BRIEF_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_screen_emit_stop(ev_out *out, const run_container_stop *event) {
    unsigned char *payload = ev_reserve(out, RUN_CONTAINER_STOP, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_screen_emit_ask(ev_out *out, const run_output_wanted *event) {
    unsigned char *payload = ev_reserve(out, RUN_OUTPUT_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
