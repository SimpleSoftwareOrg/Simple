#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/factory_work/run/run_agent/tests/agent_bench.h"

enum { BENCH_AREA = 262144, BENCH_STEP = 131072, BENCH_JOURNAL = 2097152, BENCH_SECOND = 1000000, BENCH_FILL = 0x55,
       BENCH_SCRATCH = 512 };

typedef struct bench_record {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    unsigned char payload[AGENT_BENCH_RECORD];
} bench_record;

static const int64_t bench_t0 = 1700000000000000;
static evtest_kit bench_kit;
static run_agent_state bench_agents;
static const char *bench_blobs[AGENT_BENCH_BLOBS];
static uint32_t bench_blob_bytes[AGENT_BENCH_BLOBS];
static uint32_t bench_blob_count;
static bench_record bench_log[AGENT_BENCH_LOG];
static uint32_t bench_logged;
static int64_t bench_now;
static _Alignas(8) unsigned char bench_area[BENCH_AREA];
static _Alignas(8) unsigned char bench_scratch[BENCH_SCRATCH];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL];

static const ev_instance bench_instances[] = {
    {.module = &run_agent_module, .state = &bench_agents, .state_bytes = sizeof bench_agents},
};

static const ev_subsystem bench_subsystem = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances, .instance_count = 1};

static const ev_kind_ref bench_inputs[] = {
    {RUN_CONTAINER_WANTED, &run_container_wanted_entry},
    {RUN_PROC_OUTPUT_STORED, &proc_output_stored_entry},
    {RUN_PROC_EXITED, &proc_exited_entry},
    {RUN_PROC_KILLED, &proc_killed_entry},
    {RUN_PROC_TIMED_OUT, &proc_timed_out_entry},
    {RUN_PROC_UNKNOWN, &proc_unknown_entry},
    {RUN_PROC_START_REFUSED, &proc_start_refused_entry},
    {RUN_REFUSED, &run_refused_entry},
    {RUN_LOST, &run_lost_entry},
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
        *bytes = bench_blob_bytes[blob];
        return (const unsigned char *)bench_blobs[blob];
    }
    return NULL;
}

const evtest *agent_bench_view(void) {
    return &bench_kit.bench;
}

bool agent_bench_open(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &bench_subsystem, .module = "run.agent",
                            .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .blobs = bench_blob_of};
    memset(&bench_agents, 0, sizeof bench_agents);
    memset(bench_log, 0, sizeof bench_log);
    bench_logged = 0;
    bench_blob_count = 0;
    bench_now = bench_t0;
    if (evtest_kit_open(&bench_kit, &config, &extra, NULL) != EVTEST_OK) return false;
    return evtest_kit_start(&bench_kit, 1u, bench_now) == EVTEST_OK;
}

static void bench_keep(void) {
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench) && bench_logged < AGENT_BENCH_LOG; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        bench_record *record = &bench_log[bench_logged];
        if (!evtest_output(&bench_kit.bench, index, &head, &payload)) continue;
        record->kind = head.kind;
        record->len = head.len;
        memcpy(record->payload, payload, head.len < AGENT_BENCH_RECORD ? head.len : AGENT_BENCH_RECORD);
        bench_logged++;
    }
}

static evtest_rc bench_step(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_now, .stored = false};
    evtest_rc stepped;
    bench_now += BENCH_SECOND;
    stepped = evtest_kit_step(&bench_kit, &event);
    bench_keep();
    return stepped;
}

static evtest_rc bench_stored(proc_output_stored *stored, const char *bytes, uint32_t len) {
    if (bench_blob_count >= AGENT_BENCH_BLOBS) return EVTEST_ARG;
    bench_blobs[bench_blob_count] = bytes;
    bench_blob_bytes[bench_blob_count] = len;
    bench_hash(bench_blob_count, stored->hash);
    bench_blob_count++;
    stored->length = len;
    return bench_step(RUN_PROC_OUTPUT_STORED, stored, sizeof *stored);
}

evtest_rc agent_bench_want(uint64_t run_id) {
    run_container_wanted want = {.run_id = run_id, .task_id = AGENT_BENCH_TASK, .wall_limit_ms = AGENT_BENCH_WALL};
    return bench_step(RUN_CONTAINER_WANTED, &want, sizeof want);
}

evtest_rc agent_bench_chunk(uint64_t run_id, uint32_t index, const char *bytes, uint32_t len) {
    proc_output_stored stored = {.run_id = run_id, .index = index, .stream = PROC_STREAM_STDOUT};
    return bench_stored(&stored, bytes, len);
}

evtest_rc agent_bench_stderr(uint64_t run_id, uint32_t index, const char *bytes) {
    proc_output_stored stored = {.run_id = run_id, .index = index, .stream = PROC_STREAM_STDERR};
    return bench_stored(&stored, bytes, testfit_u32(strlen(bytes)));
}

evtest_rc agent_bench_lost_chunk(uint64_t run_id, uint32_t index) {
    proc_output_stored stored = {.run_id = run_id, .index = index, .length = 1u, .stream = PROC_STREAM_STDOUT};
    bench_hash(UINT32_MAX, stored.hash);
    return bench_step(RUN_PROC_OUTPUT_STORED, &stored, sizeof stored);
}

evtest_rc agent_bench_exit(uint64_t run_id, int32_t code, uint8_t term_kind, uint32_t chunks) {
    proc_exited exited = {.run_id = run_id, .exit_code = code, .term_kind = term_kind, .stdout_chunks = chunks};
    if (term_kind == PROC_TERM_SIGNALED) exited.signal = AGENT_BENCH_SIGNAL;
    return bench_step(RUN_PROC_EXITED, &exited, sizeof exited);
}

static evtest_rc bench_run_end(uint16_t kind, uint64_t run_id) {
    run_refused refused = {.run_id = run_id, .task_id = AGENT_BENCH_TASK, .reason = RUN_REFUSED_AT_CAPACITY};
    run_lost lost = {.task_id = AGENT_BENCH_TASK, .run_id = run_id, .request_kind = RUN_PROC_START_WANTED,
                     .reason = RUN_LOST_RESTARTED};
    if (kind == RUN_REFUSED) return bench_step(kind, &refused, sizeof refused);
    if (kind == RUN_LOST) return bench_step(kind, &lost, sizeof lost);
    return EVTEST_ARG;
}

evtest_rc agent_bench_end(uint16_t kind, uint64_t run_id, uint8_t reason) {
    proc_killed killed = {.run_id = run_id, .signal = AGENT_BENCH_TERM, .reason = reason};
    proc_timed_out timed = {.run_id = run_id, .wall_limit_ms = AGENT_BENCH_WALL, .signal = AGENT_BENCH_SIGNAL};
    proc_unknown unknown = {.run_id = run_id, .request_kind = RUN_PROC_START_WANTED, .reason = PROC_UNKNOWN_LOST_CHILD};
    proc_start_refused refused = {.run_id = run_id, .reason = PROC_REFUSED_BAD_CWD};
    if (kind == RUN_PROC_KILLED) return bench_step(kind, &killed, sizeof killed);
    if (kind == RUN_PROC_TIMED_OUT) return bench_step(kind, &timed, sizeof timed);
    if (kind == RUN_PROC_UNKNOWN) return bench_step(kind, &unknown, sizeof unknown);
    if (kind == RUN_PROC_START_REFUSED) return bench_step(kind, &refused, sizeof refused);
    return bench_run_end(kind, run_id);
}

const run_agent_table *agent_bench_table(void) {
    return &bench_agents.table;
}

const run_agent_slot *agent_bench_slot(uint64_t run_id) {
    uint32_t index = run_agent_index(&bench_agents.table, run_id);
    return index < RUN_AGENT_SLOTS ? &bench_agents.table.slots[index] : NULL;
}

uint32_t agent_bench_count(void) {
    return bench_logged;
}

uint32_t agent_bench_kinds(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < bench_logged; index++) {
        if (bench_log[index].kind == kind) found++;
    }
    return found;
}

static bool bench_copy(const bench_record *record, void *event, uint32_t len) {
    memcpy(event, record->payload, len < AGENT_BENCH_RECORD ? len : AGENT_BENCH_RECORD);
    return record->len >= len && len <= AGENT_BENCH_RECORD;
}

bool agent_bench_output(uint16_t kind, uint32_t nth, void *event, uint32_t len) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < bench_logged; index++) {
        if (bench_log[index].kind != kind) continue;
        if (seen == nth) return bench_copy(&bench_log[index], event, len);
        seen++;
    }
    return false;
}

bool agent_bench_find(uint16_t kind, uint64_t run_id, void *event, uint32_t len) {
    for (uint32_t index = bench_logged; index > 0u; index--) {
        const bench_record *record = &bench_log[index - 1u];
        uint64_t found;
        memcpy(&found, record->payload, sizeof found);
        if (record->kind == kind && found == run_id) return bench_copy(record, event, len);
    }
    return false;
}
