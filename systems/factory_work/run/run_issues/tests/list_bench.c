#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/factory_work/run/run_issues/tests/list_bench.h"

enum { BENCH_AREA = 262144, BENCH_STEP = 131072, BENCH_JOURNAL = 1048576, BENCH_SECOND = 1000000, BENCH_FILL = 0x33 };

enum { BENCH_SCRATCH = sizeof(run_issues_room) > RUN_KEEP_SCRATCH_BYTES ? sizeof(run_issues_room) : RUN_KEEP_SCRATCH_BYTES };

static const int64_t bench_t0 = 1700000000000000;
static evtest_kit bench_kit;
static run_table bench_table;
static run_issues_state bench_issues;
static const char *bench_blob;
static uint64_t bench_starts;
static int64_t bench_now;
static _Alignas(8) unsigned char bench_area[BENCH_AREA];
static _Alignas(16) unsigned char bench_scratch[BENCH_SCRATCH];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL];

static const ev_instance bench_instances[] = {
    {.module = &run_keep_module, .state = &bench_table, .state_bytes = sizeof bench_table},
    {.module = &run_issues_module, .state = &bench_issues, .state_bytes = sizeof bench_issues},
};

static const ev_subsystem bench_subsystem = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances, .instance_count = 2};

static const ev_kind_ref bench_inputs[] = {
    {RUN_ISSUES_WANTED, &run_issues_wanted_entry},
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

static const unsigned char *bench_blob_of(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    *bytes = 0;
    if (bench_blob == NULL || hash[0] != BENCH_FILL) return NULL;
    *bytes = testfit_u32(strlen(bench_blob));
    return (const unsigned char *)bench_blob;
}

const evtest *list_bench_view(void) {
    return &bench_kit.bench;
}

bool list_bench_open(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &bench_subsystem, .module = "run.issues",
                            .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .blobs = bench_blob_of};
    memset(&bench_table, 0, sizeof bench_table);
    memset(&bench_issues, 0, sizeof bench_issues);
    bench_blob = NULL;
    bench_starts = 0;
    bench_now = bench_t0;
    return evtest_kit_open(&bench_kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_rc list_bench_start(void) {
    bench_starts++;
    bench_now += BENCH_SECOND;
    return evtest_kit_start(&bench_kit, bench_starts, bench_now);
}

static evtest_rc bench_step(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .stored = false};
    bench_now += BENCH_SECOND;
    event.time_us = bench_now;
    return evtest_kit_step(&bench_kit, &event);
}

evtest_rc list_bench_ask(void) {
    run_issues_wanted ask = {.ask_seq = 1u};
    return bench_step(RUN_ISSUES_WANTED, &ask, sizeof ask);
}

evtest_rc list_bench_output(uint64_t step_id, uint8_t stream, const char *text) {
    proc_output_stored stored = {.run_id = step_id, .length = testfit_u32(strlen(text)), .stream = stream};
    memset(stored.hash, BENCH_FILL, sizeof stored.hash);
    bench_blob = text;
    return bench_step(RUN_PROC_OUTPUT_STORED, &stored, sizeof stored);
}

evtest_rc list_bench_exit(uint64_t step_id, int32_t code, uint32_t chunks) {
    proc_exited exited = {.run_id = step_id, .stdout_chunks = chunks, .exit_code = code, .term_kind = PROC_TERM_EXITED};
    return bench_step(RUN_PROC_EXITED, &exited, sizeof exited);
}

evtest_rc list_bench_end(uint16_t kind, uint64_t step_id) {
    run_lost lost = {.task_id = 1u, .run_id = step_id, .request_kind = RUN_PROC_START_WANTED,
                     .reason = RUN_LOST_RESTARTED};
    proc_killed killed = {.run_id = step_id, .signal = 15, .reason = PROC_KILL_CANCEL};
    proc_timed_out timed = {.run_id = step_id, .wall_limit_ms = RUN_ISSUES_STEP_WALL_MS, .signal = 9};
    proc_unknown unknown = {.run_id = step_id, .request_kind = RUN_PROC_START_WANTED, .reason = PROC_UNKNOWN_LOST_CHILD};
    proc_start_refused refused = {.run_id = step_id, .reason = PROC_REFUSED_BAD_CWD};
    if (kind == RUN_PROC_KILLED) return bench_step(kind, &killed, sizeof killed);
    if (kind == RUN_PROC_TIMED_OUT) return bench_step(kind, &timed, sizeof timed);
    if (kind == RUN_PROC_UNKNOWN) return bench_step(kind, &unknown, sizeof unknown);
    if (kind == RUN_PROC_START_REFUSED) return bench_step(kind, &refused, sizeof refused);
    if (kind == RUN_LOST) return bench_step(kind, &lost, sizeof lost);
    return EVTEST_ARG;
}

evtest_rc list_bench_refold(void) {
    return evtest_kit_refold(&bench_kit);
}

const run_issues_book *list_bench_book(void) {
    return &bench_issues.book;
}

uint32_t list_bench_kinds(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench_kit.bench, index, &head, &payload) && head.kind == kind) found++;
    }
    return found;
}

bool list_bench_failed(uint8_t reason) {
    run_issues_failed failed = {.reason = reason};
    evtest_expect expected = {.kind = RUN_ISSUES_FAILED, .len = sizeof failed, .payload = &failed};
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        if (evtest_output_is(&bench_kit.bench, index, &expected)) return true;
    }
    return false;
}

bool list_bench_wanted(run_wanted *want, const char *tail) {
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench_kit.bench, index, &head, &payload) || head.kind != RUN_WANTED) continue;
        memcpy(want, payload, sizeof *want);
        return head.len == RUN_WANTED_BYTES + strlen(tail) && memcmp(payload + RUN_WANTED_BYTES, tail, strlen(tail)) == 0;
    }
    return false;
}
