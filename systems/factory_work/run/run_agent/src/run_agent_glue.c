#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_agent/src/run_agent_glue.h"

static void run_agent_thunk_stored(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    run_agent_on_stored(view, head, &event, out);
}

static void run_agent_thunk_exited(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_agent_on_exited(view, head, &event, out);
}

static void run_agent_thunk_killed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    run_agent_on_killed(view, head, &event, out);
}

static void run_agent_thunk_timed_out(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    run_agent_on_timed_out(view, head, &event, out);
}

static void run_agent_thunk_unknown(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    run_agent_on_unknown(view, head, &event, out);
}

static void run_agent_thunk_start_refused(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                          ev_out *out) {
    proc_start_refused event;
    memcpy(&event, payload, sizeof event);
    run_agent_on_start_refused(view, head, &event, out);
}

static void run_agent_thunk_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_refused event;
    memcpy(&event, payload, sizeof event);
    run_agent_on_refused(view, head, &event, out);
}

static void run_agent_thunk_lost(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_lost event;
    memcpy(&event, payload, sizeof event);
    run_agent_on_lost(view, head, &event, out);
}

static void run_agent_table_thunk_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    run_container_wanted event;
    memcpy(&event, payload, sizeof event);
    run_agent_table_on_wanted(state, head, &event);
}

static void run_agent_table_thunk_read(void *state, const ev_head *head, const unsigned char *payload) {
    run_agent_read event;
    memcpy(&event, payload, sizeof event);
    uint32_t fixed = sizeof event;
    ev_bytes tail = {.bytes = payload + fixed, .len = head->len - fixed};
    run_agent_table_on_read(state, head, &event, tail);
}

static void run_agent_table_thunk_ended(void *state, const ev_head *head, const unsigned char *payload) {
    run_agent_ended event;
    memcpy(&event, payload, sizeof event);
    run_agent_table_on_ended(state, head, &event);
}

static const ev_emit run_agent_stored_emits[] = {
    {.kind = RUN_AGENT_STEP, .most = RUN_AGENT_MOST_STEPS, .entry = &run_agent_step_entry},
    {.kind = RUN_AGENT_TOOL, .most = RUN_AGENT_MOST_TOOLS, .entry = &run_agent_tool_entry},
    {.kind = RUN_AGENT_USAGE, .most = RUN_AGENT_MOST_USAGES, .entry = &run_agent_usage_entry},
    {.kind = RUN_AGENT_READ, .most = 1, .entry = &run_agent_read_entry},
};

static const ev_emit run_agent_exited_emits[] = {
    {.kind = RUN_AGENT_ENDED, .most = 1, .entry = &run_agent_ended_entry},
};

static const ev_emit run_agent_killed_emits[] = {
    {.kind = RUN_AGENT_ENDED, .most = 1, .entry = &run_agent_ended_entry},
};

static const ev_emit run_agent_timed_out_emits[] = {
    {.kind = RUN_AGENT_ENDED, .most = 1, .entry = &run_agent_ended_entry},
};

static const ev_emit run_agent_unknown_emits[] = {
    {.kind = RUN_AGENT_ENDED, .most = 1, .entry = &run_agent_ended_entry},
};

static const ev_emit run_agent_start_refused_emits[] = {
    {.kind = RUN_AGENT_ENDED, .most = 1, .entry = &run_agent_ended_entry},
};

static const ev_emit run_agent_refused_emits[] = {
    {.kind = RUN_AGENT_ENDED, .most = 1, .entry = &run_agent_ended_entry},
};

static const ev_emit run_agent_lost_emits[] = {
    {.kind = RUN_AGENT_ENDED, .most = 1, .entry = &run_agent_ended_entry},
};

static const ev_handler run_agent_handlers[] = {
    {.kind = RUN_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry,
     .handle = run_agent_thunk_stored, .emits = run_agent_stored_emits,
     .emit_count = sizeof run_agent_stored_emits / sizeof run_agent_stored_emits[0]},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .handle = run_agent_thunk_exited, .emits = run_agent_exited_emits,
     .emit_count = sizeof run_agent_exited_emits / sizeof run_agent_exited_emits[0]},
    {.kind = RUN_PROC_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry,
     .handle = run_agent_thunk_killed, .emits = run_agent_killed_emits,
     .emit_count = sizeof run_agent_killed_emits / sizeof run_agent_killed_emits[0]},
    {.kind = RUN_PROC_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry,
     .handle = run_agent_thunk_timed_out, .emits = run_agent_timed_out_emits,
     .emit_count = sizeof run_agent_timed_out_emits / sizeof run_agent_timed_out_emits[0]},
    {.kind = RUN_PROC_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry,
     .handle = run_agent_thunk_unknown, .emits = run_agent_unknown_emits,
     .emit_count = sizeof run_agent_unknown_emits / sizeof run_agent_unknown_emits[0]},
    {.kind = RUN_PROC_START_REFUSED, .least = sizeof(proc_start_refused), .entry = &proc_start_refused_entry,
     .handle = run_agent_thunk_start_refused, .emits = run_agent_start_refused_emits,
     .emit_count = sizeof run_agent_start_refused_emits / sizeof run_agent_start_refused_emits[0]},
    {.kind = RUN_REFUSED, .least = sizeof(run_refused), .entry = &run_refused_entry,
     .handle = run_agent_thunk_refused, .emits = run_agent_refused_emits,
     .emit_count = sizeof run_agent_refused_emits / sizeof run_agent_refused_emits[0]},
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry,
     .handle = run_agent_thunk_lost, .emits = run_agent_lost_emits,
     .emit_count = sizeof run_agent_lost_emits / sizeof run_agent_lost_emits[0]},
};

static const ev_fold run_agent_table_folds[] = {
    {.kind = RUN_CONTAINER_WANTED, .least = sizeof(run_container_wanted), .entry = &run_container_wanted_entry,
     .fold = run_agent_table_thunk_wanted},
    {.kind = RUN_AGENT_READ, .least = sizeof(run_agent_read), .entry = &run_agent_read_entry,
     .fold = run_agent_table_thunk_read},
    {.kind = RUN_AGENT_ENDED, .least = sizeof(run_agent_ended), .entry = &run_agent_ended_entry,
     .fold = run_agent_table_thunk_ended},
};

static const ev_selector run_agent_selectors[] = {
    {.name = "run.agent", .offset = offsetof(run_agent_state, table), .bytes = sizeof(run_agent_table),
     .folds = run_agent_table_folds, .fold_count = sizeof run_agent_table_folds / sizeof run_agent_table_folds[0]},
};

static const ev_read run_agent_reads[] = {
    {.selector = "run.agent", .bytes = sizeof(run_agent_table)},
};

const ev_module run_agent_module = {
    .name = "run.agent",
    .handlers = run_agent_handlers,
    .handler_count = sizeof run_agent_handlers / sizeof run_agent_handlers[0],
    .reads = run_agent_reads,
    .read_count = sizeof run_agent_reads / sizeof run_agent_reads[0],
    .selectors = run_agent_selectors,
    .selector_count = sizeof run_agent_selectors / sizeof run_agent_selectors[0],
    .state_bytes = sizeof(run_agent_state),
    .scratch_bytes = sizeof(run_agent_pass),
};

const run_agent_table *run_agent_read_table(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_agent_table));
}

bool run_agent_emit_step(ev_out *out, const run_agent_step *event) {
    unsigned char *payload = ev_reserve(out, RUN_AGENT_STEP, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_agent_emit_tool(ev_out *out, const run_agent_tool *event) {
    unsigned char *payload = ev_reserve(out, RUN_AGENT_TOOL, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_agent_emit_usage(ev_out *out, const run_agent_usage *event) {
    unsigned char *payload = ev_reserve(out, RUN_AGENT_USAGE, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_agent_emit_ended(ev_out *out, const run_agent_ended *event) {
    unsigned char *payload = ev_reserve(out, RUN_AGENT_ENDED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

unsigned char *run_agent_emit_read(ev_out *out, const run_agent_read *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_AGENT_READ, RUN_AGENT_READ_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}
