#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/run_names/run_names.h"
#include "systems/factory_work/run/run_result/src/run_result_send.h"
#include "systems/factory_work/run/steps/steps.h"

typedef struct run_result_tail {
    size_t used;
    size_t program;
    size_t cwd;
    size_t args;
    unsigned char bytes[RUN_RESULT_TAIL_MAX];
} run_result_tail;

static const char harvest_program[] = "docker-harvest";
static const char harvest_again_program[] = "docker-harvest-again";
static const char harvest_clear_program[] = "docker-harvest-clear";
static const char agent_clear_program[] = "docker-agent-clear";
static const char *const removal_programs[] = {agent_clear_program, harvest_clear_program};
static const char scan_program[] = "factory-scan";
static const char step_dir[] = "hooks";
static const char hex_digits[] = "0123456789abcdef";

enum { HEX_PER_BYTE = 2, HEX_NIBBLE_BITS = 4, HEX_NIBBLE_MASK = 15, HEX_TEXT = RUN_RESULT_HASH * HEX_PER_BYTE + 1 };

typedef struct run_result_step {
    const char *program;
    uint64_t run_id;
    uint64_t task_id;
    uint32_t wall_ms;
    uint16_t args;
    uint8_t field;
} run_result_step;

static void tail_put(run_result_tail *tail, const void *text, size_t len) {
    if (len > RUN_RESULT_TAIL_MAX - tail->used) return;
    memcpy(tail->bytes + tail->used, text, len);
    tail->used += len;
}

static void tail_start(run_result_tail *tail, const char *program) {
    memset(tail, 0, sizeof *tail);
    tail_put(tail, program, strlen(program));
    tail->program = tail->used;
    tail_put(tail, step_dir, strlen(step_dir));
    tail->cwd = tail->used - tail->program;
}

static void send_step(ev_out *out, const run_result_step *step, run_result_tail *tail) {
    tail->args = tail->used - tail->program - tail->cwd;
    run_wanted want = {.run_id = steps_id(step->run_id, step->field), .task_id = step->task_id,
                       .wall_limit_ms = step->wall_ms, .arg_count = step->args,
                       .program_bytes = core_at_most_u16(tail->program, RUN_RESULT_TAIL_MAX),
                       .cwd_bytes = core_at_most_u16(tail->cwd, RUN_RESULT_TAIL_MAX),
                       .args_bytes = core_at_most_u32(tail->args, RUN_RESULT_TAIL_MAX), .stream_mask = RUN_RESULT_STREAM_MASK};
    unsigned char *rest = run_result_emit_wanted(out, &want, core_at_most_u32(tail->used, RUN_RESULT_TAIL_MAX));
    if (rest == NULL) return;
    memcpy(rest, tail->bytes, tail->used);
    ev_commit(out);
}

static void tail_number(run_result_tail *tail, uint64_t number) {
    char digits[RUN_NAMES_DIGITS_MAX + 1] = {0};
    size_t len = run_names_decimal(number, digits);
    tail_put(tail, digits, len + 1u);
}

void run_result_send_harvest(ev_out *out, uint64_t run_id, uint64_t task_id, uint8_t field) {
    const char *program = field == STEPS_HARVEST ? harvest_program : harvest_again_program;
    run_result_step step = {.program = program, .run_id = run_id, .task_id = task_id,
                            .wall_ms = RUN_RESULT_WALL_MS, .args = RUN_RESULT_IDS, .field = field};
    run_result_tail tail;
    tail_start(&tail, step.program);
    for (uint32_t index = 0; index < RUN_RESULT_IDS; index++) tail_number(&tail, run_id);
    send_step(out, &step, &tail);
}

static void send_named(ev_out *out, run_result_step *step, uint64_t run_id) {
    run_result_tail tail;
    tail_start(&tail, step->program);
    for (uint32_t index = 0; index < step->args; index++) tail_number(&tail, run_id);
    send_step(out, step, &tail);
}

void run_result_send_clear(ev_out *out, uint64_t run_id, uint64_t task_id) {
    run_result_step step = {.program = harvest_clear_program, .run_id = run_id, .task_id = task_id,
                            .wall_ms = RUN_RESULT_CLEAR_WALL_MS, .args = RUN_RESULT_HARVEST_NAMES,
                            .field = STEPS_HARVEST_CLEAR};
    send_named(out, &step, run_id);
}

void run_result_send_removal(ev_out *out, const run_result_removal *removal) {
    uint16_t names = removal->target == RUN_RESULT_TARGET_HARVEST ? RUN_RESULT_HARVEST_NAMES : 1u;
    run_result_step step = {.program = removal_programs[removal->target], .run_id = removal->seed,
                            .task_id = removal->task_id, .wall_ms = RUN_RESULT_CLEAR_WALL_MS, .args = names,
                            .field = removal->field};
    send_named(out, &step, removal->run_id);
}

static void tail_hash(run_result_tail *tail, const uint8_t *hash) {
    char text[HEX_TEXT] = {0};
    for (size_t index = 0; index < RUN_RESULT_HASH; index++) {
        text[index * HEX_PER_BYTE] = hex_digits[hash[index] >> HEX_NIBBLE_BITS];
        text[index * HEX_PER_BYTE + 1u] = hex_digits[hash[index] & HEX_NIBBLE_MASK];
    }
    tail_put(tail, text, sizeof text);
}

bool run_result_report_kept(const run_result_slot *slot) {
    return slot->chunks[RUN_RESULT_ERR] == 1u && slot->bytes[RUN_RESULT_ERR] <= RUN_RESULT_REPORT_MAX;
}

void run_result_send_scan(ev_out *out, const run_result_slot *slot, uint64_t task_id, uint8_t field) {
    run_result_step step = {.program = scan_program, .run_id = slot->run_id, .task_id = task_id,
                            .wall_ms = RUN_RESULT_SCAN_WALL_MS, .args = RUN_RESULT_SCAN_ARGS, .field = field};
    const uint8_t *patch = slot->hash[slot->chunks[RUN_RESULT_OUT] > 0u ? RUN_RESULT_OUT : RUN_RESULT_ERR];
    run_result_tail tail;
    tail_start(&tail, step.program);
    tail_hash(&tail, patch);
    tail_hash(&tail, run_result_report_kept(slot) ? slot->hash[RUN_RESULT_ERR] : patch);
    send_step(out, &step, &tail);
}

void run_result_send_failed(ev_out *out, uint64_t run_id, uint8_t why) {
    run_patch_failed failed = {.run_id = run_id, .step = RUN_PATCH_LAST_STEP, .reason = why};
    run_result_emit_failed(out, &failed);
}

static void send_ready(ev_out *out, const run_patch_ready *ready, const void *rows) {
    unsigned char *rest = run_result_emit_ready(out, ready, ready->rows_bytes);
    if (rest == NULL) return;
    if (ready->rows_bytes > 0u) memcpy(rest, rows, ready->rows_bytes);
    ev_commit(out);
}

void run_result_send_unscanned(ev_out *out, const run_result_slot *slot, uint8_t verdict) {
    run_patch_ready ready = {.run_id = slot->run_id, .bytes = slot->bytes[RUN_RESULT_OUT], .verdict = verdict};
    send_ready(out, &ready, NULL);
}

void run_result_send_unread(ev_out *out, const run_result_slot *slot, uint8_t verdict) {
    run_patch_ready ready = {.run_id = slot->run_id, .bytes = slot->bytes[RUN_RESULT_OUT], .verdict = verdict,
                             .has_report = run_result_report_kept(slot) ? 1u : 0u};
    if (ready.has_report != 0u) memcpy(ready.report, slot->hash[RUN_RESULT_ERR], RUN_RESULT_HASH);
    send_ready(out, &ready, NULL);
}

void run_result_send_check(ev_out *out, const run_result_slot *slot) {
    run_patch_check check = {.run_id = slot->run_id, .bytes = slot->bytes[RUN_RESULT_OUT],
                             .has_report = run_result_report_kept(slot) ? 1u : 0u};
    memcpy(check.patch, slot->hash[RUN_RESULT_OUT], RUN_RESULT_HASH);
    if (check.has_report != 0u) memcpy(check.report, slot->hash[RUN_RESULT_ERR], RUN_RESULT_HASH);
    run_result_emit_check(out, &check);
}

void run_result_send_read(ev_out *out, const run_patch_check *asked, const patch_sum *sum, uint8_t verdict) {
    run_patch_ready ready = {.run_id = asked->run_id, .bytes = asked->bytes, .added = sum->added,
                             .removed = sum->removed, .files = sum->files, .verdict = verdict,
                             .has_report = asked->has_report, .rows_bytes = sum->rows_bytes};
    memcpy(ready.patch, asked->patch, RUN_RESULT_HASH);
    memcpy(ready.report, asked->report, RUN_RESULT_HASH);
    send_ready(out, &ready, sum->rows);
}
