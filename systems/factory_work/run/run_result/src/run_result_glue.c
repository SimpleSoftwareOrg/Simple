#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_result/src/run_result_glue.h"

static void run_result_thunk_boot(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    run_result_on_boot(view, head, &event, out);
}

static void run_result_thunk_ended(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_agent_ended event;
    memcpy(&event, payload, sizeof event);
    run_result_on_ended(view, head, &event, out);
}

static void run_result_thunk_exited(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_result_on_exited(view, head, &event, out);
}

static void run_result_thunk_check(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_patch_check event;
    memcpy(&event, payload, sizeof event);
    run_result_on_check(view, head, &event, out);
}

static void run_result_thunk_ready(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_patch_ready event;
    memcpy(&event, payload, sizeof event);
    run_result_on_ready(view, head, &event, out);
}

static void run_result_thunk_killed(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    run_result_on_killed(view, head, &event, out);
}

static void run_result_thunk_timed_out(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    run_result_on_timed_out(view, head, &event, out);
}

static void run_result_thunk_unknown(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    run_result_on_unknown(view, head, &event, out);
}

static void run_result_thunk_start_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    proc_start_refused event;
    memcpy(&event, payload, sizeof event);
    run_result_on_start_refused(view, head, &event, out);
}

static void run_result_thunk_refused(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_refused event;
    memcpy(&event, payload, sizeof event);
    run_result_on_refused(view, head, &event, out);
}

static void run_result_thunk_lost(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    run_lost event;
    memcpy(&event, payload, sizeof event);
    run_result_on_lost(view, head, &event, out);
}

static void run_result_table_thunk_ended(void *state, const ev_head *head, const unsigned char *payload) {
    run_agent_ended event;
    memcpy(&event, payload, sizeof event);
    run_result_table_on_ended(state, head, &event);
}

static void run_result_table_thunk_stored(void *state, const ev_head *head, const unsigned char *payload) {
    proc_output_stored event;
    memcpy(&event, payload, sizeof event);
    run_result_table_on_stored(state, head, &event);
}

static void run_result_table_thunk_wanted(void *state, const ev_head *head, const unsigned char *payload) {
    run_wanted event;
    memcpy(&event, payload, sizeof event);
    run_result_table_on_wanted(state, head, &event);
}

static void run_result_table_thunk_check(void *state, const ev_head *head, const unsigned char *payload) {
    run_patch_check event;
    memcpy(&event, payload, sizeof event);
    run_result_table_on_check(state, head, &event);
}

static void run_result_table_thunk_ready(void *state, const ev_head *head, const unsigned char *payload) {
    run_patch_ready event;
    memcpy(&event, payload, sizeof event);
    run_result_table_on_ready(state, head, &event);
}

static void run_result_table_thunk_refused(void *state, const ev_head *head, const unsigned char *payload) {
    run_refused event;
    memcpy(&event, payload, sizeof event);
    run_result_table_on_refused(state, head, &event);
}

static void run_result_table_thunk_failed(void *state, const ev_head *head, const unsigned char *payload) {
    run_patch_failed event;
    memcpy(&event, payload, sizeof event);
    run_result_table_on_failed(state, head, &event);
}

static void run_result_table_thunk_exited(void *state, const ev_head *head, const unsigned char *payload) {
    proc_exited event;
    memcpy(&event, payload, sizeof event);
    run_result_table_on_exited(state, head, &event);
}

static void run_result_table_thunk_killed(void *state, const ev_head *head, const unsigned char *payload) {
    proc_killed event;
    memcpy(&event, payload, sizeof event);
    run_result_table_on_killed(state, head, &event);
}

static void run_result_table_thunk_timed_out(void *state, const ev_head *head, const unsigned char *payload) {
    proc_timed_out event;
    memcpy(&event, payload, sizeof event);
    run_result_table_on_timed_out(state, head, &event);
}

static void run_result_table_thunk_unknown(void *state, const ev_head *head, const unsigned char *payload) {
    proc_unknown event;
    memcpy(&event, payload, sizeof event);
    run_result_table_on_unknown(state, head, &event);
}

static void run_result_table_thunk_start_refused(void *state, const ev_head *head, const unsigned char *payload) {
    proc_start_refused event;
    memcpy(&event, payload, sizeof event);
    run_result_table_on_start_refused(state, head, &event);
}

static void run_result_table_thunk_lost(void *state, const ev_head *head, const unsigned char *payload) {
    run_lost event;
    memcpy(&event, payload, sizeof event);
    run_result_table_on_lost(state, head, &event);
}

static void run_result_table_thunk_tick(void *state, const ev_head *head, const unsigned char *payload) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    run_result_table_on_tick(state, head, &event);
}

static void run_result_table_thunk_wake(void *state, const ev_head *head, const unsigned char *payload) {
    clock_wake event;
    memcpy(&event, payload, sizeof event);
    run_result_table_on_wake(state, head, &event);
}

static void run_result_table_thunk_boot(void *state, const ev_head *head, const unsigned char *payload) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    run_result_table_on_boot(state, head, &event);
}

static void run_result_thunk_tick(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    clock_tick event;
    memcpy(&event, payload, sizeof event);
    run_result_on_tick(view, head, &event, out);
}

static const ev_emit run_result_boot_emits[] = {
    {.kind = RUN_WANTED, .most = RUN_RESULT_SLOTS, .entry = &run_wanted_entry},
    {.kind = RUN_PATCH_FAILED, .most = RUN_RESULT_SLOTS, .entry = &run_patch_failed_entry},
};

static const ev_emit run_result_ended_emits[] = {
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
    {.kind = RUN_PATCH_FAILED, .most = 1, .entry = &run_patch_failed_entry},
};

static const ev_emit run_result_exited_emits[] = {
    {.kind = RUN_WANTED, .most = RUN_RESULT_ENDING_WANTS, .entry = &run_wanted_entry},
    {.kind = RUN_PATCH_FAILED, .most = 1, .entry = &run_patch_failed_entry},
    {.kind = RUN_PATCH_READY, .most = 1, .entry = &run_patch_ready_entry},
    {.kind = RUN_PATCH_CHECK, .most = 1, .entry = &run_patch_check_entry},
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_result_check_emits[] = {
    {.kind = RUN_PATCH_FAILED, .most = 1, .entry = &run_patch_failed_entry},
    {.kind = RUN_PATCH_READY, .most = 1, .entry = &run_patch_ready_entry},
};

static const ev_emit run_result_ready_emits[] = {
    {.kind = RUN_REPORT_READ, .most = 1, .entry = &run_report_read_entry},
};

static const ev_emit run_result_killed_emits[] = {
    {.kind = RUN_WANTED, .most = RUN_RESULT_ENDING_WANTS, .entry = &run_wanted_entry},
    {.kind = RUN_PATCH_FAILED, .most = 1, .entry = &run_patch_failed_entry},
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_result_timed_out_emits[] = {
    {.kind = RUN_WANTED, .most = RUN_RESULT_ENDING_WANTS, .entry = &run_wanted_entry},
    {.kind = RUN_PATCH_FAILED, .most = 1, .entry = &run_patch_failed_entry},
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_result_unknown_emits[] = {
    {.kind = RUN_WANTED, .most = RUN_RESULT_ENDING_WANTS, .entry = &run_wanted_entry},
    {.kind = RUN_PATCH_FAILED, .most = 1, .entry = &run_patch_failed_entry},
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_result_start_refused_emits[] = {
    {.kind = RUN_WANTED, .most = RUN_RESULT_ENDING_WANTS, .entry = &run_wanted_entry},
    {.kind = RUN_PATCH_FAILED, .most = 1, .entry = &run_patch_failed_entry},
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_result_refused_emits[] = {
    {.kind = RUN_PATCH_FAILED, .most = 1, .entry = &run_patch_failed_entry},
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_result_lost_emits[] = {
    {.kind = RUN_PATCH_FAILED, .most = 1, .entry = &run_patch_failed_entry},
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_emit run_result_tick_emits[] = {
    {.kind = RUN_WANTED, .most = RUN_RESULT_SLOTS, .entry = &run_wanted_entry},
    {.kind = RUN_CLOCK_WAKE, .most = 1, .entry = &clock_wake_entry},
};

static const ev_handler run_result_handlers[] = {
    {.kind = RUN_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry, .handle = run_result_thunk_tick,
     .emits = run_result_tick_emits, .emit_count = sizeof run_result_tick_emits / sizeof run_result_tick_emits[0]},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = run_result_thunk_boot, .emits = run_result_boot_emits,
     .emit_count = sizeof run_result_boot_emits / sizeof run_result_boot_emits[0]},
    {.kind = RUN_AGENT_ENDED, .least = sizeof(run_agent_ended), .entry = &run_agent_ended_entry,
     .handle = run_result_thunk_ended, .emits = run_result_ended_emits,
     .emit_count = sizeof run_result_ended_emits / sizeof run_result_ended_emits[0]},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .handle = run_result_thunk_exited, .emits = run_result_exited_emits,
     .emit_count = sizeof run_result_exited_emits / sizeof run_result_exited_emits[0]},
    {.kind = RUN_PATCH_CHECK, .least = sizeof(run_patch_check), .entry = &run_patch_check_entry,
     .handle = run_result_thunk_check, .emits = run_result_check_emits,
     .emit_count = sizeof run_result_check_emits / sizeof run_result_check_emits[0]},
    {.kind = RUN_PATCH_READY, .least = sizeof(run_patch_ready), .entry = &run_patch_ready_entry,
     .handle = run_result_thunk_ready, .emits = run_result_ready_emits,
     .emit_count = sizeof run_result_ready_emits / sizeof run_result_ready_emits[0]},
    {.kind = RUN_PROC_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry,
     .handle = run_result_thunk_killed, .emits = run_result_killed_emits,
     .emit_count = sizeof run_result_killed_emits / sizeof run_result_killed_emits[0]},
    {.kind = RUN_PROC_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry,
     .handle = run_result_thunk_timed_out, .emits = run_result_timed_out_emits,
     .emit_count = sizeof run_result_timed_out_emits / sizeof run_result_timed_out_emits[0]},
    {.kind = RUN_PROC_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry,
     .handle = run_result_thunk_unknown, .emits = run_result_unknown_emits,
     .emit_count = sizeof run_result_unknown_emits / sizeof run_result_unknown_emits[0]},
    {.kind = RUN_PROC_START_REFUSED, .least = sizeof(proc_start_refused), .entry = &proc_start_refused_entry,
     .handle = run_result_thunk_start_refused, .emits = run_result_start_refused_emits,
     .emit_count = sizeof run_result_start_refused_emits / sizeof run_result_start_refused_emits[0]},
    {.kind = RUN_REFUSED, .least = sizeof(run_refused), .entry = &run_refused_entry,
     .handle = run_result_thunk_refused, .emits = run_result_refused_emits,
     .emit_count = sizeof run_result_refused_emits / sizeof run_result_refused_emits[0]},
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry,
     .handle = run_result_thunk_lost, .emits = run_result_lost_emits,
     .emit_count = sizeof run_result_lost_emits / sizeof run_result_lost_emits[0]},
};

static const ev_fold run_result_table_folds[] = {
    {.kind = RUN_WANTED, .least = sizeof(run_wanted), .entry = &run_wanted_entry,
     .fold = run_result_table_thunk_wanted},
    {.kind = RUN_AGENT_ENDED, .least = sizeof(run_agent_ended), .entry = &run_agent_ended_entry,
     .fold = run_result_table_thunk_ended},
    {.kind = RUN_PROC_OUTPUT_STORED, .least = sizeof(proc_output_stored), .entry = &proc_output_stored_entry,
     .fold = run_result_table_thunk_stored},
    {.kind = RUN_PATCH_CHECK, .least = sizeof(run_patch_check), .entry = &run_patch_check_entry,
     .fold = run_result_table_thunk_check},
    {.kind = RUN_PATCH_READY, .least = sizeof(run_patch_ready), .entry = &run_patch_ready_entry,
     .fold = run_result_table_thunk_ready},
    {.kind = RUN_PATCH_FAILED, .least = sizeof(run_patch_failed), .entry = &run_patch_failed_entry,
     .fold = run_result_table_thunk_failed},
    {.kind = RUN_REFUSED, .least = sizeof(run_refused), .entry = &run_refused_entry,
     .fold = run_result_table_thunk_refused},
    {.kind = RUN_PROC_EXITED, .least = sizeof(proc_exited), .entry = &proc_exited_entry,
     .fold = run_result_table_thunk_exited},
    {.kind = RUN_PROC_KILLED, .least = sizeof(proc_killed), .entry = &proc_killed_entry,
     .fold = run_result_table_thunk_killed},
    {.kind = RUN_PROC_TIMED_OUT, .least = sizeof(proc_timed_out), .entry = &proc_timed_out_entry,
     .fold = run_result_table_thunk_timed_out},
    {.kind = RUN_PROC_UNKNOWN, .least = sizeof(proc_unknown), .entry = &proc_unknown_entry,
     .fold = run_result_table_thunk_unknown},
    {.kind = RUN_PROC_START_REFUSED, .least = sizeof(proc_start_refused), .entry = &proc_start_refused_entry,
     .fold = run_result_table_thunk_start_refused},
    {.kind = RUN_LOST, .least = sizeof(run_lost), .entry = &run_lost_entry,
     .fold = run_result_table_thunk_lost},
    {.kind = RUN_CLOCK_TICK, .least = sizeof(clock_tick), .entry = &clock_tick_entry,
     .fold = run_result_table_thunk_tick},
    {.kind = RUN_CLOCK_WAKE, .least = sizeof(clock_wake), .entry = &clock_wake_entry,
     .fold = run_result_table_thunk_wake},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .fold = run_result_table_thunk_boot},
};

static const ev_selector run_result_selectors[] = {
    {.name = "run.result", .offset = offsetof(run_result_state, table), .bytes = sizeof(run_result_table),
     .folds = run_result_table_folds, .fold_count = sizeof run_result_table_folds / sizeof run_result_table_folds[0]},
};

static const ev_read run_result_reads[] = {
    {.selector = "run.result", .bytes = sizeof(run_result_table)},
};

const ev_module run_result_module = {
    .name = "run.result",
    .handlers = run_result_handlers,
    .handler_count = sizeof run_result_handlers / sizeof run_result_handlers[0],
    .reads = run_result_reads,
    .read_count = sizeof run_result_reads / sizeof run_result_reads[0],
    .selectors = run_result_selectors,
    .selector_count = sizeof run_result_selectors / sizeof run_result_selectors[0],
    .state_bytes = sizeof(run_result_state),
    .scratch_bytes = sizeof(run_result_room),
};

const run_result_table *run_result_read_table(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_result_table));
}

unsigned char *run_result_emit_wanted(ev_out *out, const run_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_WANTED, RUN_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

unsigned char *run_result_emit_ready(ev_out *out, const run_patch_ready *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_PATCH_READY, RUN_PATCH_READY_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool run_result_emit_failed(ev_out *out, const run_patch_failed *event) {
    unsigned char *payload = ev_reserve(out, RUN_PATCH_FAILED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_result_emit_check(ev_out *out, const run_patch_check *event) {
    unsigned char *payload = ev_reserve(out, RUN_PATCH_CHECK, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}

bool run_result_emit_read(ev_out *out, const run_report_read *event) {
    unsigned char *payload = ev_reserve(out, RUN_REPORT_READ, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
