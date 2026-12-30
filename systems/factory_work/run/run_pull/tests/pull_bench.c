#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/factory_work/run/run_pull/tests/pull_bench.h"

enum {
    BENCH_AREA = 262144,
    BENCH_STEP = 131072,
    BENCH_JOURNAL = 2097152,
    BENCH_SECOND = 1000000,
    BENCH_FILL = 0x55,
    BENCH_WALL_MS = 120000,
    BENCH_LONG_MS = 86400000,
    BENCH_TAIL = 4,
    BENCH_POSTERS = 2,
    BENCH_SCRATCH = RUN_KEEP_SCRATCH_BYTES > RUN_PULL_TABLE_BYTES ? RUN_KEEP_SCRATCH_BYTES : RUN_PULL_TABLE_BYTES
};

typedef struct bench_blob {
    const void *bytes;
    size_t len;
} bench_blob;

_Static_assert(sizeof(bench_blob) == 16, "a bench blob is 16 bytes");

static const int64_t bench_t0 = 1700000000000000;
static evtest_kit bench_kit;
static run_table bench_runs;
static run_pull_state bench_pull;
static bench_blob bench_blobs[PULL_BENCH_BLOBS];
static uint32_t bench_blob_count;
static uint64_t bench_starts;
static int64_t bench_now;
static _Alignas(8) unsigned char bench_area[BENCH_AREA];
static _Alignas(16) unsigned char bench_scratch[BENCH_SCRATCH];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL];

static const ev_instance bench_instances[] = {
    {.module = &run_keep_module, .state = &bench_runs, .state_bytes = sizeof bench_runs},
    {.module = &run_pull_module, .state = &bench_pull, .state_bytes = sizeof bench_pull},
};

static const ev_subsystem bench_subsystem = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances,
    .instance_count = sizeof bench_instances / sizeof bench_instances[0]};

static const ev_kind_ref bench_inputs[] = {
    {RUN_WANTED, &run_wanted_entry},
    {RUN_PUBLISHED, &run_published_entry},
    {RUN_PULL_SEEN, &run_pull_seen_entry},
    {RUN_PROC_OUTPUT_STORED, &proc_output_stored_entry},
    {RUN_PROC_EXITED, &proc_exited_entry},
    {RUN_PROC_KILLED, &proc_killed_entry},
    {RUN_PROC_TIMED_OUT, &proc_timed_out_entry},
    {RUN_PROC_UNKNOWN, &proc_unknown_entry},
    {RUN_PROC_START_REFUSED, &proc_start_refused_entry},
    {RUN_REFUSED, &run_refused_entry},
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

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    clockwake_need need = clockwake_least(run_pull_need(&bench_pull.table), run_keep_need(&bench_runs));
    (void)bench;
    (void)context;
    (void)time_known;
    return (evtest_need){.seconds = need.seconds, .data_time = need.data_time};
}

static const evtest_need_config bench_clock = {.need = bench_need, .wake_selector = "run.pull",
                                               .wake_offset = offsetof(run_pull_table, wake_s),
                                               .tick_kind = RUN_CLOCK_TICK, .wake_kind = RUN_CLOCK_WAKE,
                                               .posters = BENCH_POSTERS};

const evtest *pull_bench_view(void) {
    return &bench_kit.bench;
}

bool pull_bench_open(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &bench_subsystem, .module = "run.pull",
                            .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .blobs = bench_blob_of,
                               .need = &bench_clock};
    memset(&bench_runs, 0, sizeof bench_runs);
    memset(&bench_pull, 0, sizeof bench_pull);
    bench_blob_count = 0;
    bench_starts = 1;
    bench_now = bench_t0;
    if (evtest_kit_open(&bench_kit, &config, &extra, NULL) != EVTEST_OK) return false;
    return evtest_kit_start(&bench_kit, bench_starts, bench_now) == EVTEST_OK;
}

static evtest_rc bench_step(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_now, .stored = false};
    bench_now += BENCH_SECOND;
    return evtest_kit_step(&bench_kit, &event);
}

evtest_rc pull_bench_published(uint64_t run_id, uint32_t issue, uint32_t pull) {
    run_published published = {.run_id = run_id, .issue = issue, .pull = pull};
    memset(published.head, '0', sizeof published.head);
    return bench_step(RUN_PUBLISHED, &published, sizeof published);
}

evtest_idle pull_bench_idle(void) {
    evtest_idle_clock clock = {.time_us = bench_now, .tick_kind = RUN_CLOCK_TICK, .wake_kind = RUN_CLOCK_WAKE};
    return evtest_kit_idle(&bench_kit, &clock);
}

evtest_rc pull_bench_tick(uint32_t missed, uint32_t at_s) {
    clock_tick tick = {.missed = missed, .at_s = at_s, .asked_s = at_s};
    return bench_step(RUN_CLOCK_TICK, &tick, sizeof tick);
}

bool pull_bench_asks_after(uint32_t wait_s) {
    if (pull_bench_tick(0u, 1u) != EVTEST_OK || pull_bench_kinds(RUN_WANTED) != 0u) return false;
    if (pull_bench_tick(wait_s - 2u, wait_s) != EVTEST_OK || pull_bench_kinds(RUN_WANTED) != 0u) return false;
    return pull_bench_tick(0u, wait_s + 1u) == EVTEST_OK && pull_bench_kinds(RUN_WANTED) == 1u;
}

evtest_rc pull_bench_live(uint64_t run_id) {
    unsigned char record[RUN_WANTED_BYTES + BENCH_TAIL];
    run_wanted want = {.run_id = run_id, .wall_limit_ms = BENCH_LONG_MS, .program_bytes = 2, .cwd_bytes = 2,
                       .stream_mask = 3};
    memcpy(record, &want, sizeof want);
    memcpy(record + sizeof want, "shwd", BENCH_TAIL);
    return bench_step(RUN_WANTED, record, sizeof record);
}

evtest_rc pull_bench_output_stream(uint64_t step_id, uint8_t stream, uint32_t index, const char *text) {
    proc_output_stored stored = {.run_id = step_id, .index = index, .stream = stream};
    size_t len = strlen(text);
    if (bench_blob_count >= PULL_BENCH_BLOBS) return EVTEST_ARG;
    stored.length = testfit_u32(len);
    bench_blobs[bench_blob_count] = (bench_blob){.bytes = text, .len = len};
    bench_hash(bench_blob_count, stored.hash);
    bench_blob_count++;
    return bench_step(RUN_PROC_OUTPUT_STORED, &stored, sizeof stored);
}

evtest_rc pull_bench_output(uint64_t step_id, const char *text) {
    return pull_bench_output_stream(step_id, PROC_STREAM_STDOUT, 0u, text);
}

evtest_rc pull_bench_exit(uint64_t step_id, int32_t code, uint32_t chunks) {
    proc_exited exited = {.run_id = step_id, .stdout_chunks = chunks, .exit_code = code, .term_kind = PROC_TERM_EXITED};
    return bench_step(RUN_PROC_EXITED, &exited, sizeof exited);
}

static evtest_rc ending_exited(uint64_t step_id) {
    proc_exited exited = {.run_id = step_id, .stdout_chunks = 1u, .exit_code = 1, .term_kind = PROC_TERM_EXITED};
    return bench_step(RUN_PROC_EXITED, &exited, sizeof exited);
}

static evtest_rc ending_killed(uint64_t step_id) {
    proc_killed killed = {.run_id = step_id, .signal = 15, .reason = PROC_KILL_CANCEL};
    return bench_step(RUN_PROC_KILLED, &killed, sizeof killed);
}

static evtest_rc ending_timed_out(uint64_t step_id) {
    proc_timed_out timed = {.run_id = step_id, .wall_limit_ms = BENCH_WALL_MS, .signal = 9};
    return bench_step(RUN_PROC_TIMED_OUT, &timed, sizeof timed);
}

static evtest_rc ending_unknown(uint64_t step_id) {
    proc_unknown unknown = {.run_id = step_id, .request_kind = RUN_PROC_START_WANTED, .reason = PROC_UNKNOWN_LOST_CHILD};
    return bench_step(RUN_PROC_UNKNOWN, &unknown, sizeof unknown);
}

static evtest_rc ending_start_refused(uint64_t step_id) {
    proc_start_refused refused = {.run_id = step_id, .reason = PROC_REFUSED_BAD_CWD};
    return bench_step(RUN_PROC_START_REFUSED, &refused, sizeof refused);
}

static evtest_rc ending_refused(uint64_t step_id) {
    run_refused stop = {.run_id = step_id, .task_id = 0u, .reason = RUN_REFUSED_AT_CAPACITY};
    return bench_step(RUN_REFUSED, &stop, sizeof stop);
}

static evtest_rc ending_lost(uint64_t step_id) {
    run_lost lost = {.task_id = 0u, .run_id = step_id, .request_seq = 1u, .starts = bench_starts,
                     .request_kind = RUN_PROC_START_WANTED, .reason = RUN_LOST_RESTARTED};
    return bench_step(RUN_LOST, &lost, sizeof lost);
}

evtest_rc pull_bench_end(uint16_t kind, uint64_t step_id) {
    if (kind == RUN_PROC_EXITED) return ending_exited(step_id);
    if (kind == RUN_PROC_KILLED) return ending_killed(step_id);
    if (kind == RUN_PROC_TIMED_OUT) return ending_timed_out(step_id);
    if (kind == RUN_PROC_UNKNOWN) return ending_unknown(step_id);
    if (kind == RUN_PROC_START_REFUSED) return ending_start_refused(step_id);
    if (kind == RUN_REFUSED) return ending_refused(step_id);
    if (kind == RUN_LOST) return ending_lost(step_id);
    return EVTEST_ARG;
}

evtest_rc pull_bench_seen(uint64_t run_id, uint32_t pull, uint8_t state) {
    run_pull_seen seen = {.run_id = run_id, .pull = pull, .state = state};
    return bench_step(RUN_PULL_SEEN, &seen, sizeof seen);
}

evtest_rc pull_bench_restart(void) {
    bench_starts++;
    return evtest_kit_start(&bench_kit, bench_starts, bench_now);
}

evtest_rc pull_bench_refold(void) {
    return evtest_kit_refold(&bench_kit);
}

const run_pull_table *pull_bench_table(void) {
    return &bench_pull.table;
}

const run_pull_slot *pull_bench_slot(uint64_t run_id) {
    for (uint32_t index = 0; index < RUN_PULL_SLOTS; index++) {
        const run_pull_slot *slot = &bench_pull.table.slots[index];
        if (slot->used != 0u && slot->run_id == run_id) return slot;
    }
    return NULL;
}

uint64_t pull_bench_asking_step(void) {
    for (uint32_t index = 0; index < RUN_PULL_SLOTS; index++) {
        const run_pull_slot *slot = &bench_pull.table.slots[index];
        if (slot->used != 0u && slot->asking != 0u) return steps_id(slot->step_run, STEPS_PULL);
    }
    return 0u;
}

uint64_t pull_bench_step_of(uint64_t run_id) {
    const run_pull_slot *slot = pull_bench_slot(run_id);
    if (slot == NULL || slot->step_run == 0u) return 0u;
    return steps_id(slot->step_run, STEPS_PULL);
}

const run_table *pull_bench_runs(void) {
    return &bench_runs;
}

uint32_t pull_bench_kinds(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench_kit.bench, index, &head, &payload) && head.kind == kind) found++;
    }
    return found;
}

bool pull_bench_has(uint16_t kind, const void *payload, uint32_t len) {
    evtest_expect expected = {.kind = kind, .len = len, .payload = payload};
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        if (evtest_output_is(&bench_kit.bench, index, &expected)) return true;
    }
    return false;
}

bool pull_bench_wanted(const void *tail, uint32_t len, run_wanted *fixed) {
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench_kit.bench, index, &head, &payload) || head.kind != RUN_WANTED) continue;
        if (head.len != sizeof *fixed + len || memcmp(payload + sizeof *fixed, tail, len) != 0) continue;
        memcpy(fixed, payload, sizeof *fixed);
        return true;
    }
    return false;
}
