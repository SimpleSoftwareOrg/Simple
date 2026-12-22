#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_output/tests/output_bench.h"

enum { BENCH_AREA = 131072, BENCH_STEP = 131072, BENCH_JOURNAL = 1048576, BENCH_SECOND = 1000000, BENCH_FILL = 0x33 };

typedef struct bench_blob {
    const char *bytes;
    uint32_t len;
    bool lost;
} bench_blob;

static const int64_t bench_t0 = 1700000000000000;
static evtest_kit bench_kit;
static run_table bench_table;
static run_output_state bench_outputs;
static bench_blob bench_blobs[OUTPUT_BENCH_BLOBS];
static uint32_t bench_blob_count;
static int64_t bench_now;
static _Alignas(8) unsigned char bench_area[BENCH_AREA];
static _Alignas(8) unsigned char bench_scratch[RUN_OUTPUT_SCRATCH_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL];

_Static_assert(RUN_OUTPUT_SCRATCH_BYTES >= RUN_KEEP_SCRATCH_BYTES, "one scratch serves both modules");

static const ev_instance bench_instances[] = {
    {.module = &run_keep_module, .state = &bench_table, .state_bytes = sizeof bench_table},
    {.module = &run_output_module, .state = &bench_outputs, .state_bytes = sizeof bench_outputs},
};

static const ev_subsystem bench_subsystem = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances, .instance_count = 2};

static const ev_kind_ref bench_inputs[] = {
    {RUN_WANTED, &run_wanted_entry},
    {RUN_PROC_OUTPUT_STORED, &proc_output_stored_entry},
    {RUN_OUTPUT_WANTED, &run_output_wanted_entry},
};

void output_bench_hash(uint32_t blob, uint8_t *hash) {
    memset(hash, BENCH_FILL, RUN_OUTPUT_HASH_BYTES);
    memcpy(hash, &blob, sizeof blob);
}

static const unsigned char *bench_blob_of(void *context, const unsigned char *hash, uint32_t *bytes) {
    uint8_t want[RUN_OUTPUT_HASH_BYTES];
    (void)context;
    *bytes = 0;
    for (uint32_t blob = 0; blob < bench_blob_count; blob++) {
        output_bench_hash(blob, want);
        if (bench_blobs[blob].lost || memcmp(want, hash, sizeof want) != 0) continue;
        *bytes = bench_blobs[blob].len;
        return (const unsigned char *)bench_blobs[blob].bytes;
    }
    return NULL;
}

bool output_bench_open(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &bench_subsystem, .module = "run.output",
                            .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .blobs = bench_blob_of};
    memset(&bench_table, 0, sizeof bench_table);
    memset(&bench_outputs, 0, sizeof bench_outputs);
    bench_blob_count = 0;
    bench_now = bench_t0;
    if (evtest_kit_open(&bench_kit, &config, &extra, NULL) != EVTEST_OK) return false;
    return evtest_kit_start(&bench_kit, 1u, bench_now) == EVTEST_OK;
}

uint32_t output_bench_put(const char *bytes, uint32_t len) {
    if (bench_blob_count >= OUTPUT_BENCH_BLOBS) return UINT32_MAX;
    bench_blobs[bench_blob_count] = (bench_blob){.bytes = bytes, .len = len};
    bench_blob_count++;
    return bench_blob_count - 1u;
}

void output_bench_lose(uint32_t blob) {
    if (blob < bench_blob_count) bench_blobs[blob].lost = true;
}

static evtest_rc bench_step(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_now, .stored = false};
    bench_now += BENCH_SECOND;
    return evtest_kit_step(&bench_kit, &event);
}

evtest_rc output_bench_stored(uint64_t run_id, uint8_t stream, uint32_t index, uint32_t blob) {
    proc_output_stored stored = {.run_id = run_id, .index = index, .stream = stream, .length = 1u};
    if (blob < bench_blob_count) stored.length = bench_blobs[blob].len;
    output_bench_hash(blob, stored.hash);
    return bench_step(RUN_PROC_OUTPUT_STORED, &stored, sizeof stored);
}

evtest_rc output_bench_want_run(uint64_t run_id) {
    static const char tail[] = "dockerruns/1";
    unsigned char record[sizeof(run_wanted) + sizeof tail];
    run_wanted want = {.run_id = run_id, .task_id = 3u, .wall_limit_ms = 60000u, .program_bytes = 6, .cwd_bytes = 6,
                       .stream_mask = 3};
    memcpy(record, &want, sizeof want);
    memcpy(record + sizeof want, tail, sizeof tail - 1u);
    return bench_step(RUN_WANTED, record, sizeof record - 1u);
}

evtest_rc output_bench_ask(const run_output_wanted *wanted) {
    return bench_step(RUN_OUTPUT_WANTED, wanted, sizeof *wanted);
}

uint32_t output_bench_count(void) {
    return evtest_output_count(&bench_kit.bench);
}

bool output_bench_is(uint32_t index, uint16_t kind, const void *payload, uint32_t len) {
    evtest_expect expected = {.kind = kind, .len = len, .payload = payload};
    return evtest_output_is(&bench_kit.bench, index, &expected);
}

bool output_bench_window(run_output_window *window, const char **text) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t count = output_bench_count();
    if (count == 0u || count > 2u || !evtest_output(&bench_kit.bench, count - 1u, &head, &payload)) return false;
    if (head.kind != RUN_OUTPUT_WINDOW || head.len < sizeof *window) return false;
    memcpy(window, payload, sizeof *window);
    *text = (const char *)payload + sizeof *window;
    return head.len == sizeof *window + window->text_bytes;
}

const run_output_index *output_bench_index(void) {
    return &bench_outputs.index;
}

const run_output_stream *output_bench_stream(uint64_t run_id, uint8_t stream) {
    static const run_output_stream none;
    const run_output_log *log = run_output_find(&bench_outputs.index, run_id);
    return log != NULL && stream >= 1u && stream <= RUN_OUTPUT_STREAMS ? &log->streams[stream - 1u] : &none;
}
