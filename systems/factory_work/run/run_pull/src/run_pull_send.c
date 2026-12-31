#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/run_pull/src/run_pull_glue.h"
#include "systems/factory_work/run/run_names/run_names.h"

typedef struct run_pull_tail {
    size_t used;
    size_t program;
    size_t cwd;
    size_t args;
    unsigned char bytes[RUN_PULL_TAIL_MAX];
} run_pull_tail;

_Static_assert(sizeof(run_pull_tail) == 160, "a pull tail is 160 bytes");

static const char run_pull_program[] = "gh-pull";
static const char run_pull_cwd[] = "gh";
static const char run_pull_end[] = "";

static void tail_put(run_pull_tail *tail, const void *text, size_t len) {
    if (len > RUN_PULL_TAIL_MAX - tail->used) return;
    memcpy(tail->bytes + tail->used, text, len);
    tail->used += len;
}

static void tail_build(run_pull_tail *tail, uint32_t pull) {
    char digits[RUN_NAMES_DIGITS_MAX];
    memset(tail, 0, sizeof *tail);
    tail_put(tail, run_pull_program, strlen(run_pull_program));
    tail->program = tail->used;
    tail_put(tail, run_pull_cwd, strlen(run_pull_cwd));
    tail->cwd = tail->used - tail->program;
    tail_put(tail, digits, run_names_decimal(pull, digits));
    tail_put(tail, run_pull_end, sizeof run_pull_end);
    tail->args = tail->used - tail->program - tail->cwd;
}

run_pull_table *run_pull_begin(const ev_view *view, ev_out *out) {
    uint32_t bytes = 0;
    run_pull_table *after = ev_scratch(out, &bytes);
    const run_pull_table *table = run_pull_read_table(view);
    if (after == NULL || bytes < sizeof *after || table == NULL) return NULL;
    memcpy(after, table, sizeof *after);
    return after;
}

clockwake_need run_pull_need_view(const ev_view *view, int64_t time_us) {
    (void)time_us;
    return run_pull_need(run_pull_read_table(view));
}

const clockwake_probe run_pull_clock_probe = {
    .selector = "run.pull", .wake_offset = offsetof(run_pull_table, wake_s), .need = run_pull_need_view};

bool run_pull_send_ask(ev_out *out, const run_pull_slot *slot, uint64_t tick_seq) {
    run_pull_tail tail;
    run_wanted want = {.run_id = steps_id(tick_seq, STEPS_PULL), .task_id = slot->run_id, .wall_limit_ms = RUN_PULL_STEP_WALL_MS,
                       .arg_count = 1u, .stream_mask = RUN_PULL_STREAMS};
    unsigned char *rest;
    if (want.run_id == 0u) return false;
    tail_build(&tail, slot->pull);
    want.program_bytes = core_at_most_u16(tail.program, RUN_PULL_TAIL_MAX);
    want.cwd_bytes = core_at_most_u16(tail.cwd, RUN_PULL_TAIL_MAX);
    want.args_bytes = core_at_most_u32(tail.args, RUN_PULL_TAIL_MAX);
    rest = run_pull_emit_wanted(out, &want, core_at_most_u32(tail.used, RUN_PULL_TAIL_MAX));
    if (rest == NULL) return false;
    memcpy(rest, tail.bytes, tail.used);
    ev_commit(out);
    return true;
}
