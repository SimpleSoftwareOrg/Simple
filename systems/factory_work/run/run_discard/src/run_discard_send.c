#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/run_discard/src/run_discard_send.h"
#include "systems/factory_work/run/run_names/run_names.h"

static const char run_discard_hooks[] = "hooks";
static const char run_discard_end[] = "";

typedef struct run_discard_tail {
    size_t used;
    unsigned char bytes[RUN_DISCARD_TAIL_MAX];
} run_discard_tail;

static size_t tail_put(run_discard_tail *tail, const void *text, size_t len) {
    if (len > sizeof tail->bytes - tail->used) return 0;
    memcpy(tail->bytes + tail->used, text, len);
    tail->used += len;
    return len;
}

void run_discard_send_step(ev_out *out, const run_discard_slot *slot) {
    run_wanted want = {.run_id = steps_id(slot->seq, core_at_most_u8(STEPS_DISCARD_FIRST + slot->step, STEPS_DISCARD_LAST)),
                       .task_id = slot->run_id, .wall_limit_ms = RUN_DISCARD_WALL_MS, .arg_count = 1,
                       .stream_mask = RUN_DISCARD_STREAMS};
    run_discard_tail tail = {0};
    char digits[RUN_NAMES_DIGITS_MAX];
    const char *program = run_discard_programs[slot->step];
    unsigned char *rest;
    want.program_bytes = core_at_most_u16(tail_put(&tail, program, strlen(program)), RUN_DISCARD_TAIL_MAX);
    want.cwd_bytes = core_at_most_u16(tail_put(&tail, run_discard_hooks, sizeof run_discard_hooks - 1u), RUN_DISCARD_TAIL_MAX);
    want.args_bytes = core_at_most_u32(tail_put(&tail, digits, run_names_decimal(slot->run_id, digits)), RUN_DISCARD_TAIL_MAX);
    want.args_bytes += core_at_most_u32(tail_put(&tail, run_discard_end, sizeof run_discard_end), RUN_DISCARD_TAIL_MAX);
    rest = run_discard_emit_run(out, &want, core_at_most_u32(tail.used, RUN_DISCARD_TAIL_MAX));
    if (rest == NULL) return;
    memcpy(rest, tail.bytes, tail.used);
    ev_commit(out);
}

void run_discard_send_done(ev_out *out, uint64_t run_id, uint8_t reason) {
    run_discarded done = {.run_id = run_id, .reason = reason};
    run_discard_emit_done(out, &done);
}
