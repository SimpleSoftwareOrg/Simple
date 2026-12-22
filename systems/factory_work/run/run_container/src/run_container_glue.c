#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_container/src/run_container_glue.h"

static void run_container_thunk_wanted(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                       ev_out *out) {
    run_container_wanted event;
    memcpy(&event, payload, sizeof event);
    run_container_on_wanted(view, head, &event, out);
}

static void run_container_thunk_stop(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    run_container_stop event;
    memcpy(&event, payload, sizeof event);
    run_container_on_stop(view, head, &event, out);
}

static void run_container_thunk_boot(const ev_view *view, const ev_head *head, const unsigned char *payload,
                                     ev_out *out) {
    ev_started event;
    memcpy(&event, payload, sizeof event);
    run_container_on_boot(view, head, &event, out);
}

static const ev_emit run_container_wanted_emits[] = {
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
};

static const ev_emit run_container_stop_emits[] = {
    {.kind = RUN_PROC_KILL_WANTED, .most = 1, .entry = &proc_kill_wanted_entry},
    {.kind = RUN_WANTED, .most = 1, .entry = &run_wanted_entry},
};

static const ev_emit run_container_boot_emits[] = {
    {.kind = RUN_WANTED, .most = RUN_KEEP_HELPERS_MAX, .entry = &run_wanted_entry},
};

static const ev_handler run_container_handlers[] = {
    {.kind = RUN_CONTAINER_WANTED,
     .least = sizeof(run_container_wanted),
     .entry = &run_container_wanted_entry,
     .handle = run_container_thunk_wanted,
     .emits = run_container_wanted_emits,
     .emit_count = sizeof run_container_wanted_emits / sizeof run_container_wanted_emits[0]},
    {.kind = RUN_CONTAINER_STOP,
     .least = sizeof(run_container_stop),
     .entry = &run_container_stop_entry,
     .handle = run_container_thunk_stop,
     .emits = run_container_stop_emits,
     .emit_count = sizeof run_container_stop_emits / sizeof run_container_stop_emits[0]},
    {.kind = EV_KIND_STARTED,
     .least = sizeof(ev_started),
     .entry = &ev_rt_started_entry,
     .handle = run_container_thunk_boot,
     .emits = run_container_boot_emits,
     .emit_count = sizeof run_container_boot_emits / sizeof run_container_boot_emits[0]},
};

static const ev_read run_container_reads[] = {
    {.selector = "run.table", .bytes = sizeof(run_table)},
};

const ev_module run_container_module = {
    .name = "run.container",
    .handlers = run_container_handlers,
    .handler_count = sizeof run_container_handlers / sizeof run_container_handlers[0],
    .reads = run_container_reads,
    .read_count = sizeof run_container_reads / sizeof run_container_reads[0],
    .state_bytes = 0,
};

const run_table *run_container_read_table(const ev_view *view) {
    return ev_view_state(view, 0, sizeof(run_table));
}

unsigned char *run_container_emit_wanted(ev_out *out, const run_wanted *event, uint32_t tail_bytes) {
    unsigned char *payload = ev_reserve(out, RUN_WANTED, RUN_WANTED_BYTES + tail_bytes);
    if (payload == NULL) return NULL;
    memcpy(payload, event, sizeof *event);
    return payload + sizeof *event;
}

bool run_container_emit_kill(ev_out *out, const proc_kill_wanted *event) {
    unsigned char *payload = ev_reserve(out, RUN_PROC_KILL_WANTED, sizeof *event);
    if (payload == NULL) return false;
    memcpy(payload, event, sizeof *event);
    ev_commit(out);
    return true;
}
