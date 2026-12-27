#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_screen/src/run_screen_glue.h"

static void run_screen_thunk_answered(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_answered event;
    memcpy(&event, payload, sizeof event);
    run_screen_on_answered(view, head, &event, out);
}

static void run_screen_thunk_listed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_issues_listed event;
    memcpy(&event, payload, sizeof event);
    run_screen_on_listed(view, head, &event, out);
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

static void run_screen_thunk_show_asked(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_show_asked event;
    memcpy(&event, payload, sizeof event);
    run_screen_on_show_asked(view, head, &event, out);
}

static void run_screen_thunk_show_read(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_show_read event;
    memcpy(&event, payload, sizeof event);
    run_screen_on_show_read(view, head, &event, out);
}

static void run_screen_thunk_said_read(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_said_read event;
    memcpy(&event, payload, sizeof event);
    run_screen_on_said_read(view, head, &event, out);
}

static void run_screen_view_thunk_answered(void *state, const ev_head *head, const unsigned char *payload) {
    run_answered event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_answered(state, head, &event);
}

static void run_screen_view_thunk_asked(void *state, const ev_head *head, const unsigned char *payload) {
    run_asked event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_asked(state, head, &event);
}

static void run_screen_view_thunk_again_asked(void *state, const ev_head *head, const unsigned char *payload) {
    run_again_asked event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_again_asked(state, head, &event);
}

static void run_screen_view_thunk_patch_ready(void *state, const ev_head *head, const unsigned char *payload) {
    run_patch_ready event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    run_screen_view_on_patch_ready(state, head, &event, tail);
}

static void run_screen_view_thunk_guarded(void *state, const ev_head *head, const unsigned char *payload) {
    run_patch_guarded event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    run_screen_view_on_guarded(state, head, &event, tail);
}

static void run_screen_view_thunk_window(void *state, const ev_head *head, const unsigned char *payload) {
    run_output_window event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    run_screen_view_on_window(state, head, &event, tail);
}

static void run_screen_view_thunk_show_asked(void *state, const ev_head *head, const unsigned char *payload) {
    run_show_asked event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_show_asked(state, head, &event);
}

static void run_screen_view_thunk_show_part(void *state, const ev_head *head, const unsigned char *payload) {
    run_show_part event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    run_screen_view_on_show_part(state, head, &event, tail);
}

static void run_screen_view_thunk_brief_failed(void *state, const ev_head *head, const unsigned char *payload) {
    run_brief_failed event;
    memcpy(&event, payload, sizeof event);
    run_screen_view_on_brief_failed(state, head, &event);
}

static void run_screen_view_thunk_follows(void *state, const ev_head *head, const unsigned char *payload) {
    run_follows event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    run_screen_view_on_follows(state, head, &event, tail);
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

static const ev_emit run_screen_answered_emits[] = {
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_screen_listed_emits[] = {
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_screen_stored_emits[] = {
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_screen_tick_emits[] = {
    {.kind = RUN_OUTPUT_WANTED, .most = RUN_SCREEN_ASKS, .entry = &run_output_wanted_entry},
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_screen_boot_emits[] = {
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_screen_show_asked_emits[] = {
    {.kind = RUN_SHOW_READ, .most = 1, .entry = &run_show_read_entry},
    {.kind = RUN_SAID_READ, .most = 1, .entry = &run_said_read_entry},
    {.kind = RUN_SHOW_PART, .most = 1, .entry = &run_show_part_entry},
    {.kind = RUN_OUTPUT_WANTED, .most = RUN_SCREEN_ASKS, .entry = &run_output_wanted_entry},
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_screen_show_read_emits[] = {
    {.kind = RUN_SHOW_PART, .most = 1, .entry = &run_show_part_entry},
};

static const ev_handler run_screen_handlers[] = {
    {.kind = RUN_ANSWERED, .least = sizeof(run_answered), .entry = &run_answered_entry,
     .handle = run_screen_thunk_answered, .emits = run_screen_answered_emits,
     .emit_count = sizeof run_screen_answered_emits / sizeof run_screen_answered_emits[0]},
    {.kind = RUN_ISSUES_LISTED, .least = sizeof(run_issues_listed), .entry = &run_issues_listed_entry,
     .handle = run_screen_thunk_listed, .emits = run_screen_listed_emits,
     .emit_count = sizeof run_screen_listed_emits / sizeof run_screen_listed_emits[0]},
    {.kind = RUN_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry,
     .handle = run_screen_thunk_stored, .emits = run_screen_stored_emits,
     .emit_count = sizeof run_screen_stored_emits / sizeof run_screen_stored_emits[0]},
    {.kind = RUN_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .handle = run_screen_thunk_tick, .emits = run_screen_tick_emits,
     .emit_count = sizeof run_screen_tick_emits / sizeof run_screen_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = run_screen_thunk_boot, .emits = run_screen_boot_emits,
     .emit_count = sizeof run_screen_boot_emits / sizeof run_screen_boot_emits[0]},
    {.kind = RUN_SHOW_ASKED, .least = sizeof(run_show_asked), .entry = &run_show_asked_entry,
     .handle = run_screen_thunk_show_asked, .emits = run_screen_show_asked_emits,
     .emit_count = sizeof run_screen_show_asked_emits / sizeof run_screen_show_asked_emits[0]},
    {.kind = RUN_SHOW_READ, .least = sizeof(run_show_read), .entry = &run_show_read_entry,
     .handle = run_screen_thunk_show_read, .emits = run_screen_show_read_emits,
     .emit_count = sizeof run_screen_show_read_emits / sizeof run_screen_show_read_emits[0]},
    {.kind = RUN_SAID_READ, .least = sizeof(run_said_read), .entry = &run_said_read_entry,
     .handle = run_screen_thunk_said_read, .emits = run_screen_show_read_emits,
     .emit_count = sizeof run_screen_show_read_emits / sizeof run_screen_show_read_emits[0]},
};

static const ev_fold run_screen_view_folds[] = {
    {.kind = RUN_ANSWERED, .least = sizeof(run_answered), .entry = &run_answered_entry,
     .fold = run_screen_view_thunk_answered},
    {.kind = RUN_ASKED, .least = sizeof(run_asked), .entry = &run_asked_entry, .fold = run_screen_view_thunk_asked},
    {.kind = RUN_AGAIN_ASKED, .least = sizeof(run_again_asked), .entry = &run_again_asked_entry,
     .fold = run_screen_view_thunk_again_asked},
    {.kind = RUN_PATCH_READY, .least = sizeof(run_patch_ready), .entry = &run_patch_ready_entry,
     .fold = run_screen_view_thunk_patch_ready},
    {.kind = RUN_PATCH_GUARDED, .least = sizeof(run_patch_guarded), .entry = &run_patch_guarded_entry,
     .fold = run_screen_view_thunk_guarded},
    {.kind = RUN_OUTPUT_WINDOW, .least = sizeof(run_output_window), .entry = &run_output_window_entry,
     .fold = run_screen_view_thunk_window},
    {.kind = RUN_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .fold = run_screen_view_thunk_tick},
    {.kind = RUN_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry, .fold = run_screen_view_thunk_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = run_screen_view_thunk_boot},
    {.kind = RUN_SHOW_ASKED, .least = sizeof(run_show_asked), .entry = &run_show_asked_entry,
     .fold = run_screen_view_thunk_show_asked},
    {.kind = RUN_SHOW_PART, .least = sizeof(run_show_part), .entry = &run_show_part_entry,
     .fold = run_screen_view_thunk_show_part},
    {.kind = RUN_BRIEF_FAILED, .least = sizeof(run_brief_failed), .entry = &run_brief_failed_entry,
     .fold = run_screen_view_thunk_brief_failed},
    {.kind = RUN_FOLLOWS, .least = sizeof(run_follows), .entry = &run_follows_entry,
     .fold = run_screen_view_thunk_follows},
};

static const ev_selector run_screen_selectors[] = {
    {.name = "run.screen", .offset = offsetof(run_screen_state, view), .bytes = sizeof(run_view),
     .folds = run_screen_view_folds, .fold_count = sizeof run_screen_view_folds / sizeof run_screen_view_folds[0]},
};

static const ev_read run_screen_reads[] = {
    {.selector = "run.screen", .bytes = sizeof(run_view)},
    {.selector = "run.output", .bytes = sizeof(run_output_index)},
    {.selector = "run.ledger", .bytes = sizeof(run_ledger_book)},
    {.selector = "run.issues", .bytes = sizeof(run_issues_book)},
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
    .scratch_bytes = sizeof(run_screen_scratch),
};

const run_view *run_screen_read_view(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_view));
}

const run_output_index *run_screen_read_outputs(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(run_output_index));
}

const run_ledger_book *run_screen_read_ledger(const ev_view *view) {
    return ev_view_state(view, 2, sizeof(run_ledger_book));
}

const run_issues_book *run_screen_read_issues(const ev_view *view) {
    return ev_view_state(view, 3, sizeof(run_issues_book));
}

bool run_screen_emit_ask(ev_out *out, const run_output_wanted *event) {
    unsigned char *payload = ev_reserve(out, RUN_OUTPUT_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_screen_emit_read(ev_out *out, const run_show_read *event) {
    unsigned char *payload = ev_reserve(out, RUN_SHOW_READ, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_screen_emit_said(ev_out *out, const run_said_read *event) {
    unsigned char *payload = ev_reserve(out, RUN_SAID_READ, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *run_screen_emit_part(ev_out *out, const run_show_part *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_SHOW_PART, RUN_SHOW_PART_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
