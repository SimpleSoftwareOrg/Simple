#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/factory_work/run/run_brief/tests/brief_bench.h"

enum { BENCH_AREA = 262144, BENCH_STEP = 131072, BENCH_JOURNAL = 2097152, BENCH_SECOND = 1000000, BENCH_FILL = 0x55 };

enum { BENCH_SCRATCH = RUN_BRIEF_SCRATCH_BYTES > RUN_KEEP_SCRATCH_BYTES ? RUN_BRIEF_SCRATCH_BYTES : RUN_KEEP_SCRATCH_BYTES };

typedef struct bench_blob {
    const void *bytes;
    size_t len;
} bench_blob;

static const int64_t bench_t0 = 1700000000000000;
static evtest_kit bench_kit;
static run_table bench_table;
static run_clone_state bench_clones;
static run_brief_state bench_briefs;
static run_ledger_state bench_ledger;
static run_ledger_book bench_book;
static bench_blob bench_blobs[BRIEF_BENCH_BLOBS];
static uint32_t bench_blob_count;
static uint64_t bench_starts;
static int64_t bench_now;
static _Alignas(8) unsigned char bench_area[BENCH_AREA];
static _Alignas(16) unsigned char bench_scratch[BENCH_SCRATCH];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL];

static const ev_instance bench_instances[] = {
    {.module = &run_keep_module, .state = &bench_table, .state_bytes = sizeof bench_table},
    {.module = &run_ledger_module, .state = &bench_ledger, .state_bytes = sizeof bench_ledger},
    {.module = &run_container_module},
    {.module = &run_clone_module, .state = &bench_clones, .state_bytes = sizeof bench_clones},
    {.module = &run_brief_module, .state = &bench_briefs, .state_bytes = sizeof bench_briefs},
};

static const ev_subsystem bench_subsystem = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances,
    .instance_count = sizeof bench_instances / sizeof bench_instances[0]};

static const ev_kind_ref bench_inputs[] = {
    {RUN_FOLLOWS, &run_follows_entry},
    {RUN_BRIEF_WANTED, &run_brief_wanted_entry},
    {RUN_BRIEF_FAILED, &run_brief_failed_entry},
    {RUN_CONTAINER_STOP, &run_container_stop_entry},
    {RUN_PROC_STARTED, &proc_started_entry},
    {RUN_PROC_OUTPUT_STORED, &proc_output_stored_entry},
    {RUN_PROC_EXITED, &proc_exited_entry},
    {RUN_PROC_KILLED, &proc_killed_entry},
    {RUN_PROC_TIMED_OUT, &proc_timed_out_entry},
    {RUN_PROC_UNKNOWN, &proc_unknown_entry},
    {RUN_LOST, &run_lost_entry},
    {RUN_PROC_START_REFUSED, &proc_start_refused_entry},
    {RUN_CLOCK_TICK, &clock_tick_entry},
    {RUN_IO_BLOB_STORED, &io_blob_stored_entry},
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

const evtest *brief_bench_view(void) {
    return &bench_kit.bench;
}

bool brief_bench_open(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &bench_subsystem, .module = "run.brief",
                            .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .blobs = bench_blob_of};
    memset(&bench_table, 0, sizeof bench_table);
    memset(&bench_clones, 0, sizeof bench_clones);
    memset(&bench_briefs, 0, sizeof bench_briefs);
    memset(&bench_ledger, 0, sizeof bench_ledger);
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

bool brief_bench_steps(uint64_t run_id, uint16_t steps) {
    memset(&bench_book, 0, sizeof bench_book);
    bench_book.used = 1;
    bench_book.rows[0].run_id = run_id;
    bench_book.rows[0].step_limit = steps;
    return evtest_kit_preset(&bench_kit, "run.ledger", &bench_book, sizeof bench_book) == EVTEST_OK;
}

evtest_rc brief_bench_want(uint64_t run_id, uint32_t issue) {
    run_brief_wanted want = {.run_id = run_id, .task_id = BRIEF_BENCH_TASK, .wall_limit_ms = BRIEF_BENCH_WALL,
                             .issue = issue};
    return bench_step(RUN_BRIEF_WANTED, &want, sizeof want);
}

evtest_rc brief_bench_follows(uint64_t run_id, const char *base, const void *note, size_t len) {
    static unsigned char bytes[RUN_FOLLOWS_BYTES + RUN_NOTE_MAX];
    run_follows follows = {.run_id = run_id, .parent = 1u, .patch_bytes = 1u, .tries = 2u, .note_bytes = testfit_u16(len)};
    if (len > RUN_NOTE_MAX) return EVTEST_ARG;
    memcpy(follows.base, base, RUN_FOLLOW_HEX);
    memset(follows.patch, BENCH_FILL, sizeof follows.patch);
    memcpy(bytes, &follows, sizeof follows);
    memcpy(bytes + sizeof follows, note, len);
    return bench_step(RUN_FOLLOWS, bytes, testfit_u32(sizeof follows + len));
}

evtest_rc brief_bench_exit(uint64_t run_id, int32_t code, uint32_t chunks) {
    proc_exited exited = {.run_id = run_id, .stdout_chunks = chunks, .exit_code = code, .term_kind = PROC_TERM_EXITED};
    return bench_step(RUN_PROC_EXITED, &exited, sizeof exited);
}

evtest_rc brief_bench_end(uint16_t kind, uint64_t run_id) {
    run_lost lost = {.task_id = BRIEF_BENCH_TASK, .run_id = run_id, .request_kind = RUN_PROC_START_WANTED,
                     .reason = RUN_LOST_RESTARTED};
    proc_killed killed = {.run_id = run_id, .signal = 15, .reason = PROC_KILL_CANCEL};
    proc_timed_out timed = {.run_id = run_id, .wall_limit_ms = RUN_BRIEF_STEP_WALL_MS, .signal = 9};
    proc_unknown unknown = {.run_id = run_id, .request_kind = RUN_PROC_START_WANTED, .reason = PROC_UNKNOWN_LOST_CHILD};
    proc_start_refused refused = {.run_id = run_id, .reason = PROC_REFUSED_BAD_CWD};
    if (kind == RUN_PROC_KILLED) return bench_step(kind, &killed, sizeof killed);
    if (kind == RUN_PROC_TIMED_OUT) return bench_step(kind, &timed, sizeof timed);
    if (kind == RUN_PROC_UNKNOWN) return bench_step(kind, &unknown, sizeof unknown);
    if (kind == RUN_PROC_START_REFUSED) return bench_step(kind, &refused, sizeof refused);
    if (kind == RUN_LOST) return bench_step(kind, &lost, sizeof lost);
    return EVTEST_ARG;
}

evtest_rc brief_bench_output(uint64_t run_id, const void *bytes, size_t len) {
    proc_output_stored stored = {.run_id = run_id, .index = 0u, .length = testfit_u32(len),
                                 .stream = PROC_STREAM_STDOUT};
    if (bench_blob_count >= BRIEF_BENCH_BLOBS) return EVTEST_ARG;
    bench_blobs[bench_blob_count] = (bench_blob){.bytes = bytes, .len = len};
    bench_hash(bench_blob_count, stored.hash);
    bench_blob_count++;
    return bench_step(RUN_PROC_OUTPUT_STORED, &stored, sizeof stored);
}

evtest_rc brief_bench_stored(uint64_t run_id, uint8_t outcome, uint32_t bytes) {
    io_blob_stored stored = {.stream = brief_step_id(run_id, BRIEF_STEP_STORE), .bytes = bytes,
                             .system = BRIEF_BENCH_SYSTEM, .source = IO_SOURCE_PARTS, .outcome = outcome};
    memset(stored.hash, BRIEF_BENCH_HASH_FILL, sizeof stored.hash);
    return bench_step(RUN_IO_BLOB_STORED, &stored, sizeof stored);
}

evtest_rc brief_bench_stop(uint64_t run_id) {
    run_container_stop stop = {.run_id = run_id};
    return bench_step(RUN_CONTAINER_STOP, &stop, sizeof stop);
}

evtest_rc brief_bench_failed(uint64_t run_id, uint8_t step, uint8_t reason) {
    run_brief_failed failed = {.run_id = run_id, .task_id = BRIEF_BENCH_TASK, .step = step, .reason = reason};
    return bench_step(RUN_BRIEF_FAILED, &failed, sizeof failed);
}

evtest_rc brief_bench_restart(void) {
    bench_starts++;
    return evtest_kit_start(&bench_kit, bench_starts, bench_now);
}

void brief_bench_lose_notes(void) {
    memset(bench_briefs.table.notes, 0, sizeof bench_briefs.table.notes);
}

const run_brief_table *brief_bench_table(void) {
    return &bench_briefs.table;
}

const run_brief_slot *brief_bench_slot(uint64_t run_id) {
    uint32_t index = run_brief_index(&bench_briefs.table, run_id);
    return index < RUN_BRIEF_SLOTS ? &bench_briefs.table.slots[index] : NULL;
}

uint32_t brief_bench_kinds(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench_kit.bench, index, &head, &payload) && head.kind == kind) found++;
    }
    return found;
}

static bool bench_holds(const unsigned char *payload, uint32_t bytes, const char *word) {
    size_t len = strlen(word);
    for (size_t spot = 0; spot + len <= bytes; spot++) {
        if (memcmp(payload + spot, word, len) == 0) return true;
    }
    return false;
}

uint32_t brief_bench_holding(const char *word, uint16_t *kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench_kit.bench, index, &head, &payload) || !bench_holds(payload, head.len, word)) continue;
        *kind = head.kind;
        found++;
    }
    return found;
}

bool brief_bench_has(uint16_t kind, const void *payload, uint32_t len) {
    evtest_expect expected = {.kind = kind, .len = len, .payload = payload};
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        if (evtest_output_is(&bench_kit.bench, index, &expected)) return true;
    }
    return false;
}

typedef struct bench_tail {
    uint16_t kind;
    uint32_t fixed_bytes;
    const void *tail;
    uint32_t len;
} bench_tail;

static const unsigned char *tail_found(const bench_tail *want) {
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench_kit.bench, index, &head, &payload) || head.kind != want->kind) continue;
        if (head.len != want->fixed_bytes + want->len) continue;
        if (memcmp(payload + want->fixed_bytes, want->tail, want->len) == 0) return payload;
    }
    return NULL;
}

bool brief_bench_wanted(const void *tail, uint32_t len, run_wanted *fixed) {
    bench_tail want = {.kind = RUN_WANTED, .fixed_bytes = RUN_WANTED_BYTES, .tail = tail, .len = len};
    const unsigned char *payload = tail_found(&want);
    if (payload == NULL) return false;
    memcpy(fixed, payload, sizeof *fixed);
    return true;
}

bool brief_bench_part(const void *text, uint32_t len) {
    bench_tail want = {.kind = RUN_IO_BLOB_PART, .fixed_bytes = IO_BLOB_PART_BYTES, .tail = text, .len = len};
    return tail_found(&want) != NULL;
}
