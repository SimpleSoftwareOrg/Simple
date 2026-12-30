#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/factory_work/run/run_publish/tests/publish_bench.h"
#include "rt/require.h"

enum { BENCH_AREA = 262144, BENCH_STEP = 131072, BENCH_JOURNAL = 2097152, BENCH_SECOND = 1000000, BENCH_FILL = 0x55, BENCH_BLOB_POOL = 16384 };

enum { BENCH_SCRATCH = RUN_PUBLISH_SCRATCH_BYTES > RUN_KEEP_SCRATCH_BYTES ? RUN_PUBLISH_SCRATCH_BYTES : RUN_KEEP_SCRATCH_BYTES };

typedef struct bench_blob {
    const void *bytes;
    size_t len;
} bench_blob;

const char publish_bench_title[PUBLISH_BENCH_TITLE] = "README: name the licence";
const char publish_bench_base[RUN_RESULT_HEX + 1] = "0123456789abcdef0123456789abcdef01234567";

static const int64_t bench_t0 = 1700000000000000;
static evtest_kit bench_kit;
static run_table bench_table;
static run_ledger_state bench_ledger;
static run_publish_state bench_state;
static bench_blob bench_blobs[PUBLISH_BENCH_BLOBS];
static unsigned char bench_blob_pool[BENCH_BLOB_POOL];
static size_t bench_blob_used;
static uint32_t bench_blob_count;
static uint64_t bench_starts;
static int64_t bench_now;
static _Alignas(8) unsigned char bench_area[BENCH_AREA];
static _Alignas(16) unsigned char bench_scratch[BENCH_SCRATCH];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL];

static const ev_instance bench_instances[] = {
    {.module = &run_keep_module, .state = &bench_table, .state_bytes = sizeof bench_table},
    {.module = &run_ledger_module, .state = &bench_ledger, .state_bytes = sizeof bench_ledger},
    {.module = &run_publish_module, .state = &bench_state, .state_bytes = sizeof bench_state},
};

static const ev_subsystem bench_subsystem = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances,
    .instance_count = sizeof bench_instances / sizeof bench_instances[0]};

static const ev_kind_ref bench_inputs[] = {
    {RUN_WANTED, &run_wanted_entry},
    {RUN_PUBLISH_WANTED, &run_publish_wanted_entry},
    {RUN_PUBLISH_FOUND, &run_publish_found_entry},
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

const evtest *publish_bench_view(void) {
    return &bench_kit.bench;
}

bool publish_bench_open(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &bench_subsystem, .module = "run.publish",
                            .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .blobs = bench_blob_of};
    memset(&bench_table, 0, sizeof bench_table);
    memset(&bench_ledger, 0, sizeof bench_ledger);
    memset(&bench_state, 0, sizeof bench_state);
    bench_blob_count = 0;
    bench_blob_used = 0;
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

static void bench_blob_add(const void *bytes, size_t len, uint8_t *hash) {
    rigor_require(bench_blob_count < PUBLISH_BENCH_BLOBS && len <= sizeof bench_blob_pool - bench_blob_used);
    if (len > 0u) memcpy(bench_blob_pool + bench_blob_used, bytes, len);
    bench_blobs[bench_blob_count] = (bench_blob){.bytes = bench_blob_pool + bench_blob_used, .len = len};
    bench_blob_used += len;
    bench_hash(bench_blob_count, hash);
    bench_blob_count++;
}

run_publish_wanted publish_bench_order(uint64_t run_id, const char *patch) {
    run_publish_wanted want = {.run_id = run_id, .issue = PUBLISH_BENCH_ISSUE,
                               .patch_bytes = testfit_u32(strlen(patch)),
                               .title_bytes = sizeof publish_bench_title - 1u};
    bench_blob_add(patch, strlen(patch), want.patch);
    memcpy(want.base, publish_bench_base, sizeof want.base);
    return want;
}

void publish_bench_report(run_publish_wanted *want, const char *text) {
    bench_blob_add(text, strlen(text), want->report);
    want->has_report = 1;
}

void publish_bench_row(const run_publish_wanted *want, run_ledger_row *row) {
    memset(row, 0, sizeof *row);
    row->run_id = want->run_id;
    row->issue = want->issue;
    row->phase = RUN_PHASE_READY;
    row->verdict = RUN_PATCH_GOOD;
    row->has_report = want->has_report;
    memcpy(row->patch, want->patch, sizeof row->patch);
    memcpy(row->report, want->report, sizeof row->report);
}

evtest_rc publish_bench_want(const run_publish_wanted *want) {
    static run_ledger_row row;
    publish_bench_row(want, &row);
    return publish_bench_want_as(want, &row);
}

evtest_rc publish_bench_want_as(const run_publish_wanted *want, const run_ledger_row *row) {
    static run_ledger_book book;
    unsigned char payload[sizeof *want + sizeof publish_bench_title];
    memcpy(payload, want, sizeof *want);
    memcpy(payload + sizeof *want, publish_bench_title, want->title_bytes);
    memset(&book, 0, sizeof book);
    book.used = 1;
    book.rows[0] = *row;
    if (evtest_kit_preset(&bench_kit, "run.ledger", &book, sizeof book) != EVTEST_OK) return EVTEST_ARG;
    return bench_step(RUN_PUBLISH_WANTED, payload, testfit_u32(sizeof *want + want->title_bytes));
}

evtest_rc publish_bench_exit(uint64_t run_id, int32_t code, uint32_t chunks) {
    proc_exited exited = {.run_id = run_id, .stdout_chunks = chunks, .exit_code = code, .term_kind = PROC_TERM_EXITED};
    return bench_step(RUN_PROC_EXITED, &exited, sizeof exited);
}

evtest_rc publish_bench_signaled(uint64_t run_id) {
    proc_exited exited = {.run_id = run_id, .exit_code = 0, .signal = 9, .term_kind = PROC_TERM_SIGNALED};
    return bench_step(RUN_PROC_EXITED, &exited, sizeof exited);
}

evtest_rc publish_bench_end(uint16_t kind, uint64_t run_id) {
    run_lost lost = {.task_id = 1u, .run_id = run_id, .request_kind = RUN_PROC_START_WANTED,
                     .reason = RUN_LOST_RESTARTED};
    proc_killed killed = {.run_id = run_id, .signal = 15, .reason = PROC_KILL_CANCEL};
    proc_timed_out timed = {.run_id = run_id, .wall_limit_ms = RUN_PUBLISH_STEP_WALL_MS, .signal = 9};
    proc_unknown unknown = {.run_id = run_id, .request_kind = RUN_PROC_START_WANTED, .reason = PROC_UNKNOWN_LOST_CHILD};
    proc_start_refused refused = {.run_id = run_id, .reason = PROC_REFUSED_BAD_CWD};
    if (kind == RUN_PROC_KILLED) return bench_step(kind, &killed, sizeof killed);
    if (kind == RUN_PROC_TIMED_OUT) return bench_step(kind, &timed, sizeof timed);
    if (kind == RUN_PROC_UNKNOWN) return bench_step(kind, &unknown, sizeof unknown);
    if (kind == RUN_PROC_START_REFUSED) return bench_step(kind, &refused, sizeof refused);
    if (kind == RUN_LOST) return bench_step(kind, &lost, sizeof lost);
    return EVTEST_ARG;
}

evtest_rc publish_bench_output(uint64_t run_id, const void *bytes, size_t len) {
    proc_output_stored stored = {.run_id = run_id, .index = 0u, .length = len & UINT32_MAX,
                                 .stream = PROC_STREAM_STDOUT};
    bench_blob_add(bytes, len, stored.hash);
    return bench_step(RUN_PROC_OUTPUT_STORED, &stored, sizeof stored);
}

proc_output_stored publish_bench_piece(uint64_t run_id) {
    proc_output_stored stored = {.run_id = run_id, .length = 1u, .stream = PROC_STREAM_STDOUT};
    memcpy(stored.hash, bench_state.table.slots[0].patch, sizeof stored.hash);
    return stored;
}

evtest_rc publish_bench_store(const proc_output_stored *stored) {
    return bench_step(RUN_PROC_OUTPUT_STORED, stored, sizeof *stored);
}

evtest_rc publish_bench_same(uint64_t run_id) {
    proc_output_stored stored = publish_bench_piece(run_id);
    return publish_bench_store(&stored);
}

evtest_rc publish_bench_cut(uint64_t run_id) {
    proc_exited exited = {.run_id = run_id, .stdout_chunks = 1u, .term_kind = PROC_TERM_EXITED, .output_truncated = 1u};
    return bench_step(RUN_PROC_EXITED, &exited, sizeof exited);
}

const char *publish_bench_tip(char *lines, const char *tip, const char *parent) {
    memcpy(lines, tip, RUN_RESULT_HEX);
    lines[RUN_RESULT_HEX] = '\n';
    memcpy(lines + RUN_RESULT_HEX + 1, parent, RUN_RESULT_HEX);
    lines[2 * RUN_RESULT_HEX + 1] = '\n';
    lines[2 * RUN_RESULT_HEX + 2] = '\0';
    return lines;
}

evtest_rc publish_bench_found(uint8_t step) {
    run_publish_found found = {.run_id = PUBLISH_BENCH_RUN, .step = step};
    return bench_step(RUN_PUBLISH_FOUND, &found, sizeof found);
}

evtest_rc publish_bench_asked(uint8_t step) {
    static const char dir[] = "publish/1";
    unsigned char payload[sizeof(run_wanted) + RUN_PUBLISH_TAIL_MAX];
    size_t program = strlen(publish_programs[step]);
    run_wanted want = {.run_id = steps_id(publish_bench_seq(), testfit_signed_u8(STEPS_PUBLISH_FIRST + step)),
                       .task_id = PUBLISH_BENCH_RUN, .wall_limit_ms = RUN_PUBLISH_STEP_WALL_MS,
                       .stream_mask = RUN_PUBLISH_STREAMS, .program_bytes = testfit_u16(program),
                       .cwd_bytes = sizeof dir - 1u};
    memcpy(payload, &want, sizeof want);
    memcpy(payload + sizeof want, publish_programs[step], program);
    memcpy(payload + sizeof want + program, dir, sizeof dir - 1u);
    return bench_step(RUN_WANTED, payload, testfit_u32(sizeof want + program + sizeof dir - 1u));
}

evtest_rc publish_bench_stored(uint64_t step_id, uint8_t outcome, uint8_t fill) {
    io_blob_stored stored = {.stream = step_id, .bytes = 1u, .system = PUBLISH_BENCH_SYSTEM,
                             .source = IO_SOURCE_PARTS, .outcome = outcome};
    memset(stored.hash, fill, sizeof stored.hash);
    return bench_step(RUN_IO_BLOB_STORED, &stored, sizeof stored);
}

evtest_rc publish_bench_restart(void) {
    bench_starts++;
    return evtest_kit_start(&bench_kit, bench_starts, bench_now);
}

const run_publish_table *publish_bench_table(void) {
    return &bench_state.table;
}

uint64_t publish_bench_seq(void) {
    uint32_t index = run_publish_index(&bench_state.table, PUBLISH_BENCH_RUN);
    return index < RUN_PUBLISH_SLOTS ? bench_state.table.slots[index].seq : 0u;
}

uint32_t publish_bench_kinds(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench_kit.bench, index, &head, &payload) && head.kind == kind) found++;
    }
    return found;
}

bool publish_bench_has(uint16_t kind, const void *payload, uint32_t len) {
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

bool publish_bench_wanted(const void *tail, uint32_t len, run_wanted *fixed) {
    bench_tail want = {.kind = RUN_WANTED, .fixed_bytes = RUN_WANTED_BYTES, .tail = tail, .len = len};
    const unsigned char *payload = tail_found(&want);
    if (payload == NULL) return false;
    memcpy(fixed, payload, sizeof *fixed);
    return true;
}

bool publish_bench_part(const void *text, uint32_t len) {
    bench_tail want = {.kind = RUN_IO_BLOB_PART, .fixed_bytes = IO_BLOB_PART_BYTES, .tail = text, .len = len};
    return tail_found(&want) != NULL;
}
