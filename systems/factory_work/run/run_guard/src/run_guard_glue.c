#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_guard/src/run_guard_glue.h"

static void run_guard_table_thunk_ready(void *state, const ev_head *head, const unsigned char *payload) {
    run_patch_ready event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    run_guard_table_on_ready(state, head, &event, tail);
}

static void run_guard_thunk_ready(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_patch_ready event;
    memcpy(&event, payload, sizeof event);
    run_guard_on_ready(view, head, &event, out);
}

static void run_guard_thunk_stored(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    run_guard_on_stored(view, head, &event, out);
}

static const ev_fold run_guard_table_folds[] = {
    {.kind = RUN_PATCH_READY, .least = sizeof(run_patch_ready), .entry = &run_patch_ready_entry, .fold = run_guard_table_thunk_ready},
};

static const ev_selector run_guard_selectors[] = {
    {.name = "run.guard",
     .bytes = sizeof(run_guard_table),
     .folds = run_guard_table_folds,
     .fold_count = sizeof run_guard_table_folds / sizeof run_guard_table_folds[0]},
};

static const ev_emit run_guard_ready_emits[] = {
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
};

static const ev_emit run_guard_stored_emits[] = {
    {.kind = RUN_PATCH_GUARDED, .most = 1, .entry = &run_patch_guarded_entry},
};

static const ev_handler run_guard_handlers[] = {
    {.kind = RUN_PATCH_READY,
     .least = sizeof(run_patch_ready),
     .entry = &run_patch_ready_entry,
     .handle = run_guard_thunk_ready,
     .emits = run_guard_ready_emits,
     .emit_count = sizeof run_guard_ready_emits / sizeof run_guard_ready_emits[0]},
    {.kind = RUN_PROC_OUTPUT_STORED,
     .least = sizeof(proc_output_stored),
     .entry = &proc_output_stored_entry,
     .handle = run_guard_thunk_stored,
     .emits = run_guard_stored_emits,
     .emit_count = sizeof run_guard_stored_emits / sizeof run_guard_stored_emits[0]},
};

static const ev_read run_guard_reads[] = {
    {.selector = "run.guard", .bytes = sizeof(run_guard_table)},
    {.selector = "run.ledger", .bytes = sizeof(run_ledger_book)},
};

const ev_module run_guard_module = {
    .name = "run.guard",
    .selectors = run_guard_selectors,
    .selector_count = sizeof run_guard_selectors / sizeof run_guard_selectors[0],
    .handlers = run_guard_handlers,
    .handler_count = sizeof run_guard_handlers / sizeof run_guard_handlers[0],
    .reads = run_guard_reads,
    .read_count = sizeof run_guard_reads / sizeof run_guard_reads[0],
    .state_bytes = sizeof(run_guard_state),
    .scratch_bytes = RUN_GUARD_SCRATCH_BYTES,
};

const run_guard_table *run_guard_read_table(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_guard_table));
}

const run_ledger_book *run_guard_read_ledger(const ev_view *view) {
    return ev_view_state(view, 1, sizeof(run_ledger_book));
}

unsigned char *run_guard_emit_wanted(ev_out *out, const run_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_WANTED, RUN_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *run_guard_emit_guarded(ev_out *out, const run_patch_guarded *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_PATCH_GUARDED, RUN_PATCH_GUARDED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
