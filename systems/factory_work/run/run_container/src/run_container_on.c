#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_container/src/run_container_glue.h"
#include "systems/factory_work/run/run_names/run_names.h"
#include "systems/factory_work/run/steps/steps.h"

typedef struct run_container_tail {
    size_t used;
    size_t program;
    size_t cwd;
    size_t args;
    unsigned char bytes[RUN_CONTAINER_TAIL_MAX];
} run_container_tail;

static const char run_container_slash[] = "/";
static const char run_container_end[] = "";

static void tail_put(run_container_tail *tail, const char *text, size_t len) {
    if (len > RUN_CONTAINER_TAIL_MAX - tail->used) return;
    memcpy(tail->bytes + tail->used, text, len);
    tail->used += len;
}

static void tail_number(run_container_tail *tail, uint64_t value) {
    char digits[RUN_NAMES_DIGITS_MAX];
    tail_put(tail, digits, run_names_decimal(value, digits));
}

static void tail_build(run_container_tail *tail, const char *program, uint64_t run_id) {
    memset(tail, 0, sizeof *tail);
    tail_put(tail, program, strlen(program));
    tail->program = tail->used;
    tail_put(tail, run_names_work_dir, strlen(run_names_work_dir));
    tail_put(tail, run_container_slash, strlen(run_container_slash));
    tail_number(tail, run_id);
    tail->cwd = tail->used - tail->program;
}

static void tail_value(run_container_tail *tail, uint64_t value) {
    size_t before = tail->used;
    tail_number(tail, value);
    tail_put(tail, run_container_end, sizeof run_container_end);
    tail->args = tail->used - before;
}

static run_wanted want_of(uint64_t run_id, uint64_t task_id, uint32_t wall_limit_ms, const run_container_tail *tail) {
    run_wanted want = {.run_id = run_id, .task_id = task_id, .wall_limit_ms = wall_limit_ms,
                       .arg_count = tail->args > 0u ? 1u : 0u, .program_bytes = tail->program & UINT16_MAX,
                       .cwd_bytes = tail->cwd & UINT16_MAX, .args_bytes = tail->args & UINT32_MAX,
                       .stream_mask = RUN_CONTAINER_STREAMS};
    return want;
}

static bool send_wanted(ev_out *out, const run_wanted *want, const run_container_tail *tail) {
    unsigned char *rest = run_container_emit_wanted(out, want, tail->used & UINT32_MAX);
    if (rest == NULL) return false;
    memcpy(rest, tail->bytes, tail->used);
    ev_commit(out);
    return true;
}

static bool send_kill(ev_out *out, const run_table *table, uint64_t run_id) {
    proc_kill_wanted kill = {.starts = table->starts, .run_id = run_id, .grace_ms = RUN_CONTAINER_GRACE_MS,
                             .reason = PROC_KILL_CANCEL};
    return run_container_emit_kill(out, &kill);
}

static bool stoppable(const run_slot *slot) {
    if (slot == NULL || slot->killing != 0u) return false;
    return slot->state == RUN_STATE_REQUESTED || slot->state == RUN_STATE_STARTED;
}

void run_container_on_wanted(const ev_view *view, const ev_head *head, const run_container_wanted *event, ev_out *out) {
    run_container_tail tail;
    run_wanted want;
    (void)view;
    (void)head;
    tail_build(&tail, run_names_docker, event->run_id);
    want = want_of(event->run_id, event->task_id, event->wall_limit_ms, &tail);
    (void)send_wanted(out, &want, &tail);
}

static void send_helper(ev_out *out, const run_slot *slot) {
    run_container_tail tail;
    run_wanted want;
    tail_build(&tail, run_names_docker_kill, slot->run_id);
    tail_value(&tail, slot->run_id);
    want = want_of(run_keep_helper_id(slot->run_id), slot->task_id, RUN_CONTAINER_KILL_WALL_MS, &tail);
    (void)send_wanted(out, &want, &tail);
}

void run_container_on_stop(const ev_view *view, const ev_head *head, const run_container_stop *event, ev_out *out) {
    const run_table *table = run_container_read_table(view);
    const run_slot *slot = run_keep_find(table, event->run_id);
    (void)head;
    if (!stoppable(slot) || !send_kill(out, table, event->run_id)) return;
    send_helper(out, slot);
}

static bool open_run(const run_slot *slot) {
    if (run_keep_is_helper(slot->run_id)) return false;
    return slot->state == RUN_STATE_REQUESTED || slot->state == RUN_STATE_STARTED;
}

static bool agent_run(const run_slot *slot) {
    return open_run(slot) && steps_run(slot->run_id) == slot->run_id;
}

void run_container_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const run_table *table = run_container_read_table(view);
    (void)head;
    (void)event;
    if (table == NULL) return;
    uint32_t sent = 0;
    for (uint32_t index = 0; index < RUN_KEEP_SLOTS && sent < RUN_KEEP_HELPERS_MAX; index++) {
        if (!agent_run(&table->slots[index])) continue;
        send_helper(out, &table->slots[index]);
        sent++;
    }
}
