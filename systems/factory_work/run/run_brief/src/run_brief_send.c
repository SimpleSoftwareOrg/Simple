#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/run_brief/src/run_brief_send.h"
#include "systems/factory_work/run/run_names/run_names.h"

typedef struct run_brief_tail {
    size_t used;
    size_t program;
    size_t cwd;
    size_t args;
    uint16_t count;
    unsigned char bytes[RUN_BRIEF_TAIL_MAX];
} run_brief_tail;

static const char run_brief_slash[] = "/";
static const char run_brief_end[] = "";

static void tail_put(run_brief_tail *tail, const void *text, size_t len) {
    if (len > RUN_BRIEF_TAIL_MAX - tail->used) return;
    memcpy(tail->bytes + tail->used, text, len);
    tail->used += len;
}

static void tail_cwd(run_brief_tail *tail, uint8_t step, uint64_t run_id) {
    char digits[RUN_NAMES_DIGITS_MAX];
    if (step == BRIEF_STEP_ISSUE) {
        tail_put(tail, brief_gh_dir, strlen(brief_gh_dir));
        return;
    }
    if (step != BRIEF_STEP_PUT) {
        tail_put(tail, brief_mirror_dir, strlen(brief_mirror_dir));
        return;
    }
    tail_put(tail, brief_dir, strlen(brief_dir));
    tail_put(tail, run_brief_slash, strlen(run_brief_slash));
    tail_put(tail, digits, run_names_decimal(run_id, digits));
}

static void tail_build(run_brief_tail *tail, uint8_t step, uint64_t run_id) {
    const char *name = brief_program_name(step);
    memset(tail, 0, sizeof *tail);
    tail_put(tail, name, strlen(name));
    tail->program = tail->used;
    tail_cwd(tail, step, run_id);
    tail->cwd = tail->used - tail->program;
}

static void tail_arg(run_brief_tail *tail, const void *text, size_t len) {
    size_t before = tail->used;
    tail_put(tail, text, len);
    tail_put(tail, run_brief_end, sizeof run_brief_end);
    tail->args += tail->used - before;
    tail->count++;
}

static run_wanted step_want(const run_brief_slot *slot, uint8_t step, const run_brief_tail *tail) {
    run_wanted want = {.run_id = brief_step_id(slot->run_id, step), .task_id = slot->task_id,
                       .wall_limit_ms = RUN_BRIEF_STEP_WALL_MS, .arg_count = tail->count,
                       .program_bytes = core_at_most_u16(tail->program, RUN_BRIEF_TAIL_MAX),
                       .cwd_bytes = core_at_most_u16(tail->cwd, RUN_BRIEF_TAIL_MAX),
                       .args_bytes = core_at_most_u32(tail->args, RUN_BRIEF_TAIL_MAX), .stream_mask = RUN_BRIEF_STREAMS};
    return want;
}

static void send_tail(ev_out *out, const run_brief_slot *slot, uint8_t step, const run_brief_tail *tail) {
    run_wanted want = step_want(slot, step, tail);
    unsigned char *rest = run_brief_emit_wanted(out, &want, core_at_most_u32(tail->used, RUN_BRIEF_TAIL_MAX));
    if (rest == NULL) return;
    memcpy(rest, tail->bytes, tail->used);
    ev_commit(out);
}

void run_brief_send_step(ev_out *out, const run_brief_slot *slot, uint8_t step) {
    run_brief_tail tail;
    char digits[RUN_NAMES_DIGITS_MAX];
    if (step > BRIEF_STEP_RULES) return;
    tail_build(&tail, step, slot->run_id);
    if (step == BRIEF_STEP_ISSUE) tail_arg(&tail, digits, run_names_decimal(slot->issue, digits));
    for (uint32_t file = 0; step == BRIEF_STEP_RULES && file < RUN_BRIEF_RULE_FILES; file++) tail_arg(&tail, slot->base, RUN_BRIEF_HEX);
    send_tail(out, slot, step, &tail);
}

void run_brief_send_blob(ev_out *out, const run_brief_slot *slot, uint8_t step, const uint8_t *hash) {
    run_brief_tail tail;
    char hex[BRIEF_HASH_HEX];
    tail_build(&tail, step, slot->run_id);
    brief_hex(hash, hex);
    tail_arg(&tail, hex, sizeof hex);
    send_tail(out, slot, step, &tail);
}

void run_brief_send_failed(ev_out *out, const run_brief_slot *slot, uint8_t step, uint8_t why) {
    run_brief_failed failed = {.run_id = slot->run_id, .task_id = slot->task_id, .step = step, .reason = why};
    run_brief_emit_failed(out, &failed);
}

void run_brief_send_ready(ev_out *out, const run_brief_slot *slot) {
    run_brief_ready ready = {.run_id = slot->run_id, .task_id = slot->task_id, .bytes = slot->bytes,
                             .issue = slot->issue};
    run_clone_wanted asked = {.run_id = slot->run_id, .task_id = slot->task_id, .wall_limit_ms = slot->wall_limit_ms};
    memcpy(ready.hash, slot->hash, RUN_BRIEF_HASH_BYTES);
    memcpy(ready.base, slot->base, RUN_BRIEF_HEX);
    memcpy(asked.base, slot->base, RUN_CLONE_HEX);
    if (!run_brief_emit_ready(out, &ready)) return;
    run_brief_emit_clone(out, &asked);
}
