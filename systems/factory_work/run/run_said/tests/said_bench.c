#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_said/tests/said_bench.h"
#include "systems/factory_work/run/steps/steps.h"

enum { BENCH_AREA = 262144, BENCH_STEP = 131072, BENCH_JOURNAL = 2097152, BENCH_SECOND = 1000000, BENCH_FILL = 0x55, BENCH_OUT = 0xAA };

static const int64_t bench_t0 = 1700000000000000;
static const char bench_tail[] = "docker";
static evtest_kit bench_kit;
static run_table bench_table;
static run_said_state bench_said;
static const void *bench_bytes;
static size_t bench_len;
static uint64_t bench_starts;
static int64_t bench_now;
static bool bench_folds;
static _Alignas(8) unsigned char bench_area[BENCH_AREA];
static _Alignas(16) unsigned char bench_scratch[RUN_KEEP_SCRATCH_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL];

static const ev_instance bench_instances[] = {
    {.module = &run_keep_module, .state = &bench_table, .state_bytes = sizeof bench_table},
    {.module = &run_said_module, .state = &bench_said, .state_bytes = sizeof bench_said},
};

static const ev_subsystem bench_subsystem = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances,
    .instance_count = sizeof bench_instances / sizeof bench_instances[0]};

static const ev_kind_ref bench_inputs[] = {
    {RUN_WANTED, &run_wanted_entry},
    {RUN_REFUSED, &run_refused_entry},
    {RUN_LOST, &run_lost_entry},
    {RUN_PROC_STARTED, &proc_started_entry},
    {RUN_PROC_OUTPUT_STORED, &proc_output_stored_entry},
    {RUN_PROC_EXITED, &proc_exited_entry},
    {RUN_PROC_KILLED, &proc_killed_entry},
    {RUN_PROC_TIMED_OUT, &proc_timed_out_entry},
    {RUN_PROC_UNKNOWN, &proc_unknown_entry},
    {RUN_PROC_START_REFUSED, &proc_start_refused_entry},
    {RUN_CLOCK_TICK, &clock_tick_entry},
    {RUN_IO_BLOB_STORED, &io_blob_stored_entry},
};

void said_bench_hash(uint32_t number, uint8_t *hash) {
    memset(hash, BENCH_FILL, PROC_HASH_BYTES);
    memcpy(hash, &number, sizeof number);
}

static const unsigned char *bench_blob_of(void *context, const unsigned char *hash, uint32_t *bytes) {
    uint8_t want[PROC_HASH_BYTES];
    (void)context;
    memset(want, BENCH_OUT, sizeof want);
    *bytes = 0;
    if (bench_bytes == NULL || memcmp(want, hash, sizeof want) != 0) return NULL;
    *bytes = testfit_u32(bench_len);
    return bench_bytes;
}

const evtest *said_bench_view(void) {
    return &bench_kit.bench;
}

bool said_bench_open(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &bench_subsystem, .module = "run.said",
                            .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .blobs = bench_blob_of};
    memset(&bench_table, 0, sizeof bench_table);
    memset(&bench_said, 0, sizeof bench_said);
    bench_bytes = NULL;
    bench_folds = false;
    bench_starts = 1;
    bench_now = bench_t0;
    if (evtest_kit_open(&bench_kit, &config, &extra, NULL) != EVTEST_OK) return false;
    return evtest_kit_start(&bench_kit, bench_starts, bench_now) == EVTEST_OK;
}

static evtest_rc bench_step(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_now, .stored = bench_folds};
    bench_now += BENCH_SECOND;
    if (bench_folds) return evtest_kit_fold(&bench_kit, &event);
    return evtest_kit_step(&bench_kit, &event);
}

evtest_rc said_bench_run(uint64_t run_id) {
    unsigned char bytes[sizeof(run_wanted) + sizeof bench_tail];
    run_wanted want = {.run_id = run_id, .task_id = SAID_BENCH_TASK, .wall_limit_ms = RUN_SAID_WALL_MS,
                       .program_bytes = sizeof bench_tail - 1u, .stream_mask = PROC_STREAM_MASK_MAX};
    proc_started started = {.starts = bench_starts, .run_id = run_id};
    evtest_rc asked;
    memcpy(bytes, &want, sizeof want);
    memcpy(bytes + sizeof want, bench_tail, sizeof bench_tail);
    asked = bench_step(RUN_WANTED, bytes, sizeof want + sizeof bench_tail - 1u);
    return asked == EVTEST_OK ? bench_step(RUN_PROC_STARTED, &started, sizeof started) : asked;
}

evtest_rc said_bench_chunk(uint64_t run_id, uint8_t stream, uint32_t index) {
    proc_output_stored stored = {.run_id = run_id, .index = index, .length = 1, .stream = stream};
    said_bench_hash(index, stored.hash);
    return bench_step(RUN_PROC_OUTPUT_STORED, &stored, sizeof stored);
}

evtest_rc said_bench_exit(uint64_t run_id, uint32_t chunks, uint8_t truncated) {
    proc_exited exited = {.run_id = run_id, .stdout_chunks = chunks, .term_kind = PROC_TERM_EXITED, .output_truncated = truncated};
    return bench_step(RUN_PROC_EXITED, &exited, sizeof exited);
}

evtest_rc said_bench_end(uint16_t kind, uint64_t run_id, uint32_t chunks) {
    proc_killed killed = {.run_id = run_id, .stdout_chunks = chunks, .signal = 15, .reason = PROC_KILL_CANCEL};
    proc_timed_out timed = {.run_id = run_id, .stdout_chunks = chunks, .wall_limit_ms = RUN_SAID_WALL_MS, .signal = 9};
    proc_unknown unknown = {.run_id = run_id, .request_kind = RUN_PROC_START_WANTED, .reason = PROC_UNKNOWN_LOST_CHILD};
    proc_start_refused refused = {.run_id = run_id, .reason = PROC_REFUSED_EXEC_FAILED};
    run_refused kept = {.run_id = run_id, .task_id = SAID_BENCH_TASK, .reason = 1u};
    run_lost lost = {.run_id = run_id, .task_id = SAID_BENCH_TASK, .request_kind = RUN_PROC_START_WANTED, .reason = 1u};
    if (kind == RUN_PROC_KILLED) return bench_step(kind, &killed, sizeof killed);
    if (kind == RUN_PROC_TIMED_OUT) return bench_step(kind, &timed, sizeof timed);
    if (kind == RUN_PROC_UNKNOWN) return bench_step(kind, &unknown, sizeof unknown);
    if (kind == RUN_PROC_START_REFUSED) return bench_step(kind, &refused, sizeof refused);
    if (kind == RUN_REFUSED) return bench_step(kind, &kept, sizeof kept);
    return kind == RUN_LOST ? bench_step(kind, &lost, sizeof lost) : EVTEST_ARG;
}

evtest_rc said_bench_blob(uint64_t run_id, uint8_t outcome) {
    io_blob_stored stored = {.stream = steps_id(run_id, STEPS_SAID), .bytes = 1, .system = 1, .source = IO_SOURCE_PARTS, .outcome = outcome};
    said_bench_hash(1, stored.hash);
    return bench_step(RUN_IO_BLOB_STORED, &stored, sizeof stored);
}

evtest_rc said_bench_output(uint64_t run_id, uint8_t stream, const void *bytes, size_t len) {
    proc_output_stored stored = {.run_id = steps_id(run_id, STEPS_SAID), .length = testfit_u32(len), .stream = stream};
    memset(stored.hash, BENCH_OUT, sizeof stored.hash);
    bench_bytes = bytes;
    bench_len = len;
    return bench_step(RUN_PROC_OUTPUT_STORED, &stored, sizeof stored);
}

void said_bench_replay(bool only_folds) {
    bench_folds = only_folds;
}

void said_bench_forget(void) {
    bench_bytes = NULL;
}

evtest_rc said_bench_restart(void) {
    bench_starts++;
    return evtest_kit_start(&bench_kit, bench_starts, bench_now);
}

evtest_rc said_bench_refold(void) {
    return evtest_kit_refold(&bench_kit);
}

const run_said_table *said_bench_table(void) {
    return &bench_said.table;
}

static const unsigned char *bench_found(uint16_t kind, uint32_t *found, uint32_t *len) {
    const unsigned char *last = NULL;
    *found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench_kit.bench, index, &head, &payload) || head.kind != kind) continue;
        *len = head.len;
        last = payload;
        *found += 1u;
    }
    return last;
}

uint32_t said_bench_kinds(uint16_t kind) {
    uint32_t found = 0;
    uint32_t len = 0;
    return bench_found(kind, &found, &len) == NULL ? 0u : found;
}

bool said_bench_copy(uint16_t kind, void *into, size_t cap, size_t *len) {
    uint32_t found = 0;
    uint32_t bytes = 0;
    const unsigned char *payload = bench_found(kind, &found, &bytes);
    if (payload == NULL || bytes > cap) return false;
    memcpy(into, payload, bytes);
    *len = bytes;
    return true;
}
