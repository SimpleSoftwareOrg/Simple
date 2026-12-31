#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/factory_work/run/run_clone/tests/clone_bench.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"

enum { BENCH_AREA = 262144, BENCH_STEP = 131072, BENCH_JOURNAL = 2097152, BENCH_SECOND = 1000000, BENCH_FILL = 0x55 };
enum { BENCH_SCRATCH = RUN_CLONE_SCRATCH_BYTES > RUN_KEEP_SCRATCH_BYTES ? RUN_CLONE_SCRATCH_BYTES : RUN_KEEP_SCRATCH_BYTES };

typedef struct bench_blob {
    uint8_t hash[PROC_HASH_BYTES];
    const void *bytes;
    uint32_t len;
} bench_blob;

static const int64_t bench_t0 = 1700000000000000;
static evtest_kit bench_kit;
static run_table bench_table;
static run_clone_state bench_clones;
static bench_blob bench_blobs[CLONE_BENCH_BLOBS];
static uint32_t bench_blob_count;
static uint64_t bench_starts;
static int64_t bench_now;
static _Alignas(8) unsigned char bench_area[BENCH_AREA];
static _Alignas(8) unsigned char bench_scratch[BENCH_SCRATCH];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL];

static run_ledger_state bench_ledger;
static const ev_instance bench_instances[] = {
    {.module = &run_keep_module, .state = &bench_table, .state_bytes = sizeof bench_table},
    {.module = &run_ledger_module, .state = &bench_ledger, .state_bytes = sizeof bench_ledger},
    {.module = &run_container_module},
    {.module = &run_clone_module, .state = &bench_clones, .state_bytes = sizeof bench_clones},
};

static const ev_subsystem bench_subsystem = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances, .instance_count = 4};

static const ev_kind_ref bench_inputs[] = {
    {RUN_CLONE_WANTED, &run_clone_wanted_entry},
    {RUN_FOLLOWS, &run_follows_entry},
    {RUN_CLONE_CHECK, &run_clone_check_entry},
    {RUN_CONTAINER_STOP, &run_container_stop_entry},
    {RUN_BRIEF_FAILED, &run_brief_failed_entry},
    {RUN_PROC_STARTED, &proc_started_entry},
    {RUN_PROC_OUTPUT_STORED, &proc_output_stored_entry},
    {RUN_PROC_EXITED, &proc_exited_entry},
    {RUN_PROC_KILLED, &proc_killed_entry},
    {RUN_PROC_TIMED_OUT, &proc_timed_out_entry},
    {RUN_PROC_UNKNOWN, &proc_unknown_entry},
    {RUN_LOST, &run_lost_entry},
    {RUN_PROC_START_REFUSED, &proc_start_refused_entry},
    {RUN_CLOCK_TICK, &clock_tick_entry},
};

static void bench_hash(uint32_t blob, uint8_t *hash) {
    memset(hash, BENCH_FILL, PROC_HASH_BYTES);
    memcpy(hash, &blob, sizeof blob);
}

static const unsigned char *bench_blob_of(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    *bytes = 0;
    for (uint32_t blob = 0; blob < bench_blob_count; blob++) {
        if (memcmp(bench_blobs[blob].hash, hash, PROC_HASH_BYTES) != 0) continue;
        *bytes = bench_blobs[blob].len;
        return bench_blobs[blob].bytes;
    }
    return NULL;
}

const evtest *clone_bench_view(void) {
    return &bench_kit.bench;
}

bool clone_bench_open(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &bench_subsystem, .module = "run.clone",
                            .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .blobs = bench_blob_of};
    memset(&bench_table, 0, sizeof bench_table);
    memset(&bench_ledger, 0, sizeof bench_ledger);
    memset(&bench_clones, 0, sizeof bench_clones);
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

evtest_rc clone_bench_want(uint64_t run_id, const char *base) {
    run_clone_wanted want = {.run_id = run_id, .task_id = CLONE_BENCH_TASK, .wall_limit_ms = CLONE_BENCH_WALL};
    if (base != NULL) memcpy(want.base, base, RUN_CLONE_HEX);
    return bench_step(RUN_CLONE_WANTED, &want, sizeof want);
}

evtest_rc clone_bench_follows(uint64_t run_id, uint32_t patch_bytes, const uint8_t *patch) {
    unsigned char buf[sizeof(run_follows) + 1];
    run_follows follows = {.run_id = run_id, .parent = 99u, .patch_bytes = patch_bytes, .note_bytes = 1u, .tries = 1u};
    memcpy(follows.patch, patch, RUN_FOLLOW_HASH_BYTES);
    memcpy(buf, &follows, sizeof follows);
    buf[sizeof follows] = 'x';
    return bench_step(RUN_FOLLOWS, buf, sizeof buf);
}

evtest_rc clone_bench_check(uint64_t run_id, uint32_t patch_bytes, const uint8_t *patch) {
    run_clone_check check = {.run_id = run_id, .patch_bytes = patch_bytes};
    memcpy(check.patch, patch, RUN_FOLLOW_HASH_BYTES);
    return bench_step(RUN_CLONE_CHECK, &check, sizeof check);
}

evtest_rc clone_bench_blob(const uint8_t *hash, const void *bytes, uint32_t len) {
    if (bench_blob_count >= CLONE_BENCH_BLOBS) return EVTEST_ARG;
    memcpy(bench_blobs[bench_blob_count].hash, hash, PROC_HASH_BYTES);
    bench_blobs[bench_blob_count].bytes = bytes;
    bench_blobs[bench_blob_count].len = len;
    bench_blob_count++;
    return EVTEST_OK;
}

evtest_rc clone_bench_output_hash(uint64_t run_id, uint8_t stream, uint32_t index, const uint8_t *hash) {
    proc_output_stored stored = {.run_id = run_id, .index = index, .length = 1u, .stream = stream};
    memcpy(stored.hash, hash, PROC_HASH_BYTES);
    return bench_step(RUN_PROC_OUTPUT_STORED, &stored, sizeof stored);
}

evtest_rc clone_bench_exit(uint64_t run_id, int32_t code) {
    proc_exited exited = {.run_id = run_id, .exit_code = code, .term_kind = PROC_TERM_EXITED};
    return bench_step(RUN_PROC_EXITED, &exited, sizeof exited);
}

evtest_rc clone_bench_end(uint16_t kind, uint64_t run_id) {
    run_lost lost = {.task_id = CLONE_BENCH_TASK, .run_id = run_id, .request_kind = RUN_PROC_START_WANTED,
                     .reason = RUN_LOST_RESTARTED};
    proc_killed killed = {.run_id = run_id, .signal = 15, .reason = PROC_KILL_CANCEL};
    proc_timed_out timed = {.run_id = run_id, .wall_limit_ms = RUN_CLONE_STEP_WALL_MS, .signal = 9};
    proc_unknown unknown = {.run_id = run_id, .request_kind = RUN_PROC_START_WANTED, .reason = PROC_UNKNOWN_LOST_CHILD};
    proc_start_refused refused = {.run_id = run_id, .reason = PROC_REFUSED_BAD_CWD};
    if (kind == RUN_PROC_KILLED) return bench_step(kind, &killed, sizeof killed);
    if (kind == RUN_PROC_TIMED_OUT) return bench_step(kind, &timed, sizeof timed);
    if (kind == RUN_PROC_UNKNOWN) return bench_step(kind, &unknown, sizeof unknown);
    if (kind == RUN_PROC_START_REFUSED) return bench_step(kind, &refused, sizeof refused);
    if (kind == RUN_LOST) return bench_step(kind, &lost, sizeof lost);
    return EVTEST_ARG;
}

evtest_rc clone_bench_output(uint64_t run_id, const char *text) {
    proc_output_stored stored = {.run_id = run_id, .index = 0u, .length = testfit_u32(strlen(text)),
                                 .stream = PROC_STREAM_STDOUT};
    bench_hash(bench_blob_count, stored.hash);
    if (clone_bench_blob(stored.hash, text, stored.length) != EVTEST_OK) return EVTEST_ARG;
    return bench_step(RUN_PROC_OUTPUT_STORED, &stored, sizeof stored);
}

evtest_rc clone_bench_stop(uint64_t run_id) {
    run_container_stop stop = {.run_id = run_id};
    return bench_step(RUN_CONTAINER_STOP, &stop, sizeof stop);
}

evtest_rc clone_bench_brief_failed(uint64_t run_id, uint8_t reason) {
    run_brief_failed failed = {.run_id = run_id, .task_id = CLONE_BENCH_TASK, .reason = reason};
    return bench_step(RUN_BRIEF_FAILED, &failed, sizeof failed);
}

evtest_rc clone_bench_restart(void) {
    bench_starts++;
    return evtest_kit_start(&bench_kit, bench_starts, bench_now);
}

void clone_bench_clear_follow(uint64_t run_id) {
    uint32_t index = run_clone_follow_index(&bench_clones.table, run_id);
    if (index < RUN_CLONE_SLOTS) memset(&bench_clones.table.follows[index], 0, sizeof bench_clones.table.follows[index]);
}

const run_clone_table *clone_bench_table(void) {
    return &bench_clones.table;
}

const run_clone_slot *clone_bench_slot(uint64_t run_id) {
    uint32_t index = run_clone_index(&bench_clones.table, run_id);
    return index < RUN_CLONE_SLOTS ? &bench_clones.table.slots[index] : NULL;
}

uint32_t clone_bench_kinds(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench_kit.bench, index, &head, &payload) && head.kind == kind) found++;
    }
    return found;
}

bool clone_bench_has(uint16_t kind, const void *payload, uint32_t len) {
    evtest_expect expected = {.kind = kind, .len = len, .payload = payload};
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        if (evtest_output_is(&bench_kit.bench, index, &expected)) return true;
    }
    return false;
}

bool clone_bench_wanted(const void *tail, uint32_t len, run_wanted *fixed) {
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
