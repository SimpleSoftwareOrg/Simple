#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_discard/src/run_discard_glue.h"

static void run_discard_thunk_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    run_discard_wanted event;
    memcpy(&event, payload, sizeof event);
    run_discard_on_wanted(view, head, &event, out);
}

static void run_discard_thunk_exited(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_discard_on_exited(view, head, &event, out);
}

static void run_discard_thunk_killed(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    run_discard_on_killed(view, head, &event, out);
}

static void run_discard_thunk_timed_out(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                        ev_out *out) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    run_discard_on_timed_out(view, head, &event, out);
}

static void run_discard_thunk_unknown(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    run_discard_on_unknown(view, head, &event, out);
}

static void run_discard_thunk_start_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                            ev_out *out) {
    proc_start_refused event;
    memcpy(&event, payload, sizeof event);
    run_discard_on_start_refused(view, head, &event, out);
}

static void run_discard_thunk_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                      ev_out *out) {
    run_refused event;
    memcpy(&event, payload, sizeof event);
    run_discard_on_refused(view, head, &event, out);
}

static void run_discard_thunk_lost(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                   ev_out *out) {
    run_lost event;
    memcpy(&event, payload, sizeof event);
    run_discard_on_lost(view, head, &event, out);
}

static void run_discard_table_thunk_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    run_discard_wanted event;
    memcpy(&event, payload, sizeof event);
    run_discard_table_on_wanted(state, head, &event);
}

static void run_discard_table_thunk_done(void *state, const ev_head *head, const unsigned char *payload) {
    run_discarded event;
    memcpy(&event, payload, sizeof event);
    run_discard_table_on_done(state, head, &event);
}

static void run_discard_table_thunk_exited(void *state, const ev_head *head, const unsigned char *payload) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_discard_table_on_exited(state, head, &event);
}

static void run_discard_table_thunk_killed(void *state, const ev_head *head, const unsigned char *payload) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    run_discard_table_on_killed(state, head, &event);
}

static void run_discard_table_thunk_timed_out(void *state, const ev_head *head, const unsigned char *payload) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    run_discard_table_on_timed_out(state, head, &event);
}

static void run_discard_table_thunk_unknown(void *state, const ev_head *head, const unsigned char *payload) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    run_discard_table_on_unknown(state, head, &event);
}

static void run_discard_table_thunk_start_refused(void *state, const ev_head *head, const unsigned char *payload) {
    proc_start_refused event;
    memcpy(&event, payload, sizeof event);
    run_discard_table_on_start_refused(state, head, &event);
}

static void run_discard_table_thunk_refused(void *state, const ev_head *head, const unsigned char *payload) {
    run_refused event;
    memcpy(&event, payload, sizeof event);
    run_discard_table_on_refused(state, head, &event);
}

static void run_discard_table_thunk_lost(void *state, const ev_head *head, const unsigned char *payload) {
    run_lost event;
    memcpy(&event, payload, sizeof event);
    run_discard_table_on_lost(state, head, &event);
}

static const ev_emit run_discard_wanted_emits[] = {
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
    {.kind = RUN_DISCARDED, .most = 1, .entry = &run_discarded_entry},
};

static const ev_emit run_discard_exited_emits[] = {
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
    {.kind = RUN_DISCARDED, .most = 1, .entry = &run_discarded_entry},
};

static const ev_emit run_discard_killed_emits[] = {
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
    {.kind = RUN_DISCARDED, .most = 1, .entry = &run_discarded_entry},
};

static const ev_emit run_discard_timed_out_emits[] = {
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
    {.kind = RUN_DISCARDED, .most = 1, .entry = &run_discarded_entry},
};

static const ev_emit run_discard_unknown_emits[] = {
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
    {.kind = RUN_DISCARDED, .most = 1, .entry = &run_discarded_entry},
};

static const ev_emit run_discard_start_refused_emits[] = {
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
    {.kind = RUN_DISCARDED, .most = 1, .entry = &run_discarded_entry},
};

static const ev_emit run_discard_refused_emits[] = {
    {.kind = RUN_DISCARDED, .most = 1, .entry = &run_discarded_entry},
};

static const ev_emit run_discard_lost_emits[] = {
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
    {.kind = RUN_DISCARDED, .most = 1, .entry = &run_discarded_entry},
};

static const ev_handler run_discard_handlers[] = {
    {.kind = RUN_DISCARD_WANTED, .least = sizeof(run_discard_wanted), .entry = &run_discard_wanted_entry,
     .handle = run_discard_thunk_wanted, .emits = run_discard_wanted_emits,
     .emit_count = sizeof run_discard_wanted_emits / sizeof run_discard_wanted_emits[0]},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .handle = run_discard_thunk_exited, .emits = run_discard_exited_emits,
     .emit_count = sizeof run_discard_exited_emits / sizeof run_discard_exited_emits[0]},
    {.kind = RUN_PROC_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry,
     .handle = run_discard_thunk_killed, .emits = run_discard_killed_emits,
     .emit_count = sizeof run_discard_killed_emits / sizeof run_discard_killed_emits[0]},
    {.kind = RUN_PROC_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry,
     .handle = run_discard_thunk_timed_out, .emits = run_discard_timed_out_emits,
     .emit_count = sizeof run_discard_timed_out_emits / sizeof run_discard_timed_out_emits[0]},
    {.kind = RUN_PROC_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry,
     .handle = run_discard_thunk_unknown, .emits = run_discard_unknown_emits,
     .emit_count = sizeof run_discard_unknown_emits / sizeof run_discard_unknown_emits[0]},
    {.kind = RUN_PROC_START_REFUSED, .least = sizeof(proc_start_refused), .entry = &proc_start_refused_entry,
     .handle = run_discard_thunk_start_refused, .emits = run_discard_start_refused_emits,
     .emit_count = sizeof run_discard_start_refused_emits / sizeof run_discard_start_refused_emits[0]},
    {.kind = RUN_REFUSED, .least = sizeof(run_refused), .entry = &run_refused_entry,
     .handle = run_discard_thunk_refused, .emits = run_discard_refused_emits,
     .emit_count = sizeof run_discard_refused_emits / sizeof run_discard_refused_emits[0]},
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry,
     .handle = run_discard_thunk_lost, .emits = run_discard_lost_emits,
     .emit_count = sizeof run_discard_lost_emits / sizeof run_discard_lost_emits[0]},
};

static const ev_fold run_discard_table_folds[] = {
    {.kind = RUN_DISCARD_WANTED, .least = sizeof(run_discard_wanted), .entry = &run_discard_wanted_entry,
     .fold = run_discard_table_thunk_wanted},
    {.kind = RUN_DISCARDED, .least = sizeof(run_discarded), .entry = &run_discarded_entry,
     .fold = run_discard_table_thunk_done},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .fold = run_discard_table_thunk_exited},
    {.kind = RUN_PROC_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry,
     .fold = run_discard_table_thunk_killed},
    {.kind = RUN_PROC_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry,
     .fold = run_discard_table_thunk_timed_out},
    {.kind = RUN_PROC_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry,
     .fold = run_discard_table_thunk_unknown},
    {.kind = RUN_PROC_START_REFUSED, .least = sizeof(proc_start_refused), .entry = &proc_start_refused_entry,
     .fold = run_discard_table_thunk_start_refused},
    {.kind = RUN_REFUSED, .least = sizeof(run_refused), .entry = &run_refused_entry,
     .fold = run_discard_table_thunk_refused},
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry,
     .fold = run_discard_table_thunk_lost},
};

static const ev_selector run_discard_selectors[] = {
    {.name = "run.discard", .offset = 0, .bytes = sizeof(run_discard_table), .folds = run_discard_table_folds,
     .fold_count = sizeof run_discard_table_folds / sizeof run_discard_table_folds[0]},
};

static const ev_read run_discard_reads[] = {{.selector = "run.discard", .bytes = sizeof(run_discard_table)}};

const ev_module run_discard_module = {
    .name = "run.discard",
    .handlers = run_discard_handlers,
    .handler_count = sizeof run_discard_handlers / sizeof run_discard_handlers[0],
    .reads = run_discard_reads,
    .read_count = sizeof run_discard_reads / sizeof run_discard_reads[0],
    .selectors = run_discard_selectors,
    .selector_count = sizeof run_discard_selectors / sizeof run_discard_selectors[0],
    .state_bytes = sizeof(run_discard_state),
};

const run_discard_table *run_discard_read_table(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_discard_table));
}

unsigned char *run_discard_emit_run(ev_out *out, const run_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_WANTED, RUN_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool run_discard_emit_done(ev_out *out, const run_discarded *event) {
    unsigned char *payload = ev_reserve(out, RUN_DISCARDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
