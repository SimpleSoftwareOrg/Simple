#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/factory_work/run/run_result/tests/result_bench.h"
#include "systems/factory_work/run/steps/steps.h"

enum { BENCH_AREA = 262144, BENCH_STEP = 131072, BENCH_JOURNAL = 2097152, BENCH_SECOND = 1000000, BENCH_FILL = 0x55 };

typedef struct bench_blob {
    const void *bytes;
    size_t len;
} bench_blob;

static const int64_t bench_t0 = 1700000000000000;
static evtest_kit bench_kit;
static run_result_state bench_state;
static bench_blob bench_blobs[RESULT_BENCH_BLOBS];
static uint32_t bench_blob_count;
static uint64_t bench_starts;
static int64_t bench_now;
static uint8_t bench_harvest;
static uint8_t bench_scan;
static _Alignas(8) unsigned char bench_area[BENCH_AREA];
static _Alignas(16) unsigned char bench_scratch[RUN_RESULT_SCRATCH_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL];

static const ev_instance bench_instances[] = {
    {.module = &run_result_module, .state = &bench_state, .state_bytes = sizeof bench_state},
};

static const ev_subsystem bench_subsystem = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances,
    .instance_count = sizeof bench_instances / sizeof bench_instances[0]};

static const ev_kind_ref bench_inputs[] = {
    {RUN_AGENT_ENDED, &run_agent_ended_entry},
    {RUN_PROC_OUTPUT_STORED, &proc_output_stored_entry},
    {RUN_PROC_EXITED, &proc_exited_entry},
    {RUN_PROC_KILLED, &proc_killed_entry},
    {RUN_PROC_TIMED_OUT, &proc_timed_out_entry},
    {RUN_PROC_UNKNOWN, &proc_unknown_entry},
    {RUN_PROC_START_REFUSED, &proc_start_refused_entry},
    {RUN_REFUSED, &run_refused_entry},
    {RUN_WANTED, &run_wanted_entry},
    {RUN_LOST, &run_lost_entry},
    {RUN_CLOCK_TICK, &clock_tick_entry},
};

static void bench_hash(uint32_t blob, uint8_t *hash) {
    memset(hash, BENCH_FILL, PROC_HASH_BYTES);
    memcpy(hash, &blob, sizeof blob);
}

static const unsigned char *bench_blob_of(void *context, const unsigned char *hash, uint32_t *bytes) {
    uint8_t want[PROC_HASH_BYTES];
    (void)context;
    *bytes = 0;
    for (uint32_t blob = 0; blob < bench_blob_count; blob++) {
        bench_hash(blob, want);
        if (memcmp(want, hash, sizeof want) != 0) continue;
        *bytes = testfit_u32(bench_blobs[blob].len);
        return bench_blobs[blob].bytes;
    }
    return NULL;
}

void result_bench_steps(uint8_t harvest, uint8_t scan) {
    bench_harvest = harvest;
    bench_scan = scan;
}

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    clockwake_need need = run_result_need(&bench_state.table);
    (void)bench;
    (void)context;
    (void)time_known;
    return (evtest_need){.seconds = need.seconds, .data_time = need.data_time};
}

static const evtest_need_config bench_clock = {
    .need = bench_need, .wake_selector = "run.result", .wake_offset = offsetof(run_result_table, wake_s),
    .tick_kind = RUN_CLOCK_TICK, .wake_kind = RUN_CLOCK_WAKE};

const evtest *result_bench_view(void) {
    return &bench_kit.bench;
}

bool result_bench_open(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &bench_subsystem, .module = "run.result",
                            .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .blobs = bench_blob_of,
                               .need = &bench_clock};
    memset(&bench_state, 0, sizeof bench_state);
    bench_blob_count = 0;
    bench_now = bench_t0;
    bench_starts = 1;
    result_bench_steps(STEPS_HARVEST, STEPS_SCAN);
    if (evtest_kit_open(&bench_kit, &config, &extra, NULL) != EVTEST_OK) return false;
    return evtest_kit_start(&bench_kit, bench_starts, bench_now) == EVTEST_OK;
}

static evtest_rc bench_step(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_now, .stored = false};
    bench_now += BENCH_SECOND;
    return evtest_kit_step(&bench_kit, &event);
}

evtest_rc result_bench_cut_short(uint64_t run_id, uint8_t cause) {
    uint64_t task_id = run_id - RESULT_BENCH_RUN_PAST_TASK;
    run_agent_ended ended = {.run_id = run_id, .task_id = task_id, .outcome = 1u, .cause = cause};
    return bench_step(RUN_AGENT_ENDED, &ended, sizeof ended);
}

evtest_rc result_bench_cut_short_of(uint64_t run_id, uint64_t task_id) {
    run_agent_ended ended = {.run_id = run_id, .task_id = task_id, .outcome = 1u, .cause = RUN_AGENT_CAUSE_EXIT};
    return bench_step(RUN_AGENT_ENDED, &ended, sizeof ended);
}

evtest_rc result_bench_step_exit(uint64_t step_id, int32_t code) {
    proc_exited exited = {.run_id = step_id, .exit_code = code, .term_kind = PROC_TERM_EXITED};
    return bench_step(RUN_PROC_EXITED, &exited, sizeof exited);
}

evtest_rc result_bench_ended(uint64_t run_id) {
    evtest_rc result = result_bench_cut_short(run_id, RUN_AGENT_CAUSE_EXIT);
    if (result != EVTEST_OK) return result;
    return result_bench_step_exit(steps_id(run_id, STEPS_AGENT_CLEAR), 0);
}

evtest_rc result_bench_output(uint64_t run_id, result_bench_piece piece) {
    proc_output_stored stored = {.run_id = steps_id(run_id, bench_harvest), .index = piece.index,
                                 .length = testfit_u32(piece.len), .stream = piece.stream};
    if (bench_blob_count >= RESULT_BENCH_BLOBS) return EVTEST_ARG;
    bench_blobs[bench_blob_count] = (bench_blob){.bytes = piece.bytes, .len = piece.len};
    bench_hash(bench_blob_count, stored.hash);
    bench_blob_count++;
    return bench_step(RUN_PROC_OUTPUT_STORED, &stored, sizeof stored);
}

evtest_rc result_bench_exit(uint64_t run_id, int32_t code, bool cut) {
    proc_exited exited = {.run_id = steps_id(run_id, bench_harvest), .exit_code = code, .term_kind = PROC_TERM_EXITED,
                          .output_truncated = cut ? 1u : 0u};
    return bench_step(RUN_PROC_EXITED, &exited, sizeof exited);
}

evtest_rc result_bench_scanned(uint64_t run_id, int32_t code) {
    proc_exited exited = {.run_id = steps_id(run_id, bench_scan), .exit_code = code, .term_kind = PROC_TERM_EXITED};
    return bench_step(RUN_PROC_EXITED, &exited, sizeof exited);
}

evtest_rc result_bench_want_of(uint64_t step_id) {
    struct {
        run_wanted fixed;
        char program[1];
    } want = {.fixed = {.run_id = step_id, .task_id = RESULT_BENCH_TASK, .wall_limit_ms = 1000u, .program_bytes = 1},
              .program = {'x'}};
    return bench_step(RUN_WANTED, &want, sizeof want.fixed + sizeof want.program);
}

evtest_rc result_bench_refused_step(uint64_t step_id, uint8_t reason) {
    run_refused refused = {.run_id = step_id, .task_id = RESULT_BENCH_TASK, .reason = reason};
    return bench_step(RUN_REFUSED, &refused, sizeof refused);
}

evtest_rc result_bench_end(uint16_t kind, uint64_t run_id) {
    return result_bench_other_end(kind, steps_id(run_id, bench_harvest));
}

static evtest_rc ended_by_the_keeper(uint16_t kind, uint64_t step) {
    run_refused kept = {.run_id = step, .task_id = RESULT_BENCH_TASK, .reason = 1u};
    run_lost lost = {.run_id = step, .task_id = RESULT_BENCH_TASK, .request_kind = RUN_PROC_START_WANTED, .reason = 1u};
    if (kind == RUN_REFUSED) return bench_step(kind, &kept, sizeof kept);
    if (kind == RUN_LOST) return bench_step(kind, &lost, sizeof lost);
    return EVTEST_ARG;
}

evtest_rc result_bench_other_end(uint16_t kind, uint64_t step) {
    proc_killed killed = {.run_id = step, .signal = 15, .reason = PROC_KILL_CANCEL};
    proc_timed_out timed = {.run_id = step, .wall_limit_ms = RUN_RESULT_WALL_MS, .signal = 9};
    proc_unknown unknown = {.run_id = step, .request_kind = RUN_PROC_START_WANTED, .reason = PROC_UNKNOWN_LOST_CHILD};
    proc_start_refused refused = {.run_id = step, .reason = PROC_REFUSED_BAD_CWD};
    if (kind == RUN_PROC_EXITED) return result_bench_step_exit(step, 0);
    if (kind == RUN_PROC_KILLED) return bench_step(kind, &killed, sizeof killed);
    if (kind == RUN_PROC_TIMED_OUT) return bench_step(kind, &timed, sizeof timed);
    if (kind == RUN_PROC_UNKNOWN) return bench_step(kind, &unknown, sizeof unknown);
    if (kind == RUN_PROC_START_REFUSED) return bench_step(kind, &refused, sizeof refused);
    return ended_by_the_keeper(kind, step);
}

evtest_rc result_bench_lost_scan(uint64_t run_id) {
    run_lost lost = {.run_id = steps_id(run_id, bench_scan), .task_id = RESULT_BENCH_TASK,
                     .request_kind = RUN_PROC_START_WANTED, .reason = 1u};
    return bench_step(RUN_LOST, &lost, sizeof lost);
}

evtest_rc result_bench_deadline(uint64_t run_id) {
    run_lost lost = {.run_id = steps_id(run_id, bench_harvest), .task_id = RESULT_BENCH_TASK,
                     .request_kind = RUN_PROC_START_WANTED, .reason = RUN_LOST_DEADLINE};
    return bench_step(RUN_LOST, &lost, sizeof lost);
}

evtest_rc result_bench_tick(uint32_t seconds) {
    clock_tick tick = {.missed = seconds > 0u ? seconds - 1u : 0u};
    bench_now += (int64_t)seconds * BENCH_SECOND;
    tick.at_s = testfit_signed_u32(bench_now / BENCH_SECOND);
    return bench_step(RUN_CLOCK_TICK, &tick, sizeof tick);
}

uint32_t result_bench_wakes(void) {
    return evtest_wake_count(&bench_kit.bench);
}

evtest_rc result_bench_overdue(uint64_t step_id) {
    run_lost lost = {.run_id = step_id, .task_id = RESULT_BENCH_TASK, .request_kind = RUN_PROC_START_WANTED,
                     .reason = RUN_LOST_DEADLINE};
    return bench_step(RUN_LOST, &lost, sizeof lost);
}

evtest_rc result_bench_restart(void) {
    bench_starts++;
    bench_now += BENCH_SECOND;
    return evtest_kit_start(&bench_kit, bench_starts, bench_now);
}

void result_bench_forget(void) {
    bench_blob_count = 0;
}

const run_result_table *result_bench_table(void) {
    return &bench_state.table;
}

uint32_t result_bench_kinds(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench_kit.bench, index, &head, &payload) && head.kind == kind) found++;
    }
    return found;
}

static const unsigned char *bench_found(uint16_t kind, uint32_t *len) {
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench_kit.bench, index, &head, &payload) || head.kind != kind) continue;
        *len = head.len;
        return payload;
    }
    return NULL;
}

typedef struct bench_want {
    uint16_t kind;
    size_t fixed_bytes;
    size_t cap;
} bench_want;

static bool bench_copy(bench_want want, void *fixed, char *tail) {
    uint32_t len = 0;
    const unsigned char *payload = bench_found(want.kind, &len);
    if (payload == NULL || len < want.fixed_bytes || len - want.fixed_bytes > want.cap) return false;
    memcpy(fixed, payload, want.fixed_bytes);
    if (len > want.fixed_bytes) memcpy(tail, payload + want.fixed_bytes, len - want.fixed_bytes);
    return true;
}

bool result_bench_ready(run_patch_ready *fixed, char *rows, size_t cap) {
    bench_want want = {.kind = RUN_PATCH_READY, .fixed_bytes = sizeof *fixed, .cap = cap};
    return bench_copy(want, fixed, rows);
}

bool result_bench_answers(run_report_read *told) {
    bench_want want = {.kind = RUN_REPORT_READ, .fixed_bytes = sizeof *told, .cap = 0u};
    return bench_copy(want, told, NULL);
}

bool result_bench_failed(run_patch_failed *failed) {
    bench_want want = {.kind = RUN_PATCH_FAILED, .fixed_bytes = sizeof *failed};
    return bench_copy(want, failed, NULL);
}

bool result_bench_wanted(run_wanted *fixed, char *tail, size_t cap) {
    bench_want want = {.kind = RUN_WANTED, .fixed_bytes = sizeof *fixed, .cap = cap};
    return bench_copy(want, fixed, tail);
}
