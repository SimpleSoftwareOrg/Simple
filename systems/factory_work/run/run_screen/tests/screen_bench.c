#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_screen/tests/screen_bench.h"

enum { BENCH_AREA = 262144, BENCH_STEP = 131072, BENCH_JOURNAL = 2097152, BENCH_SECOND = 1000000, BENCH_FILL = 0x44 };

static const int64_t bench_t0 = 1700000000000000;
static evtest_kit bench_kit;
static run_table bench_table;
static run_output_state bench_outputs;
static run_screen_state bench_screen;
static const char *bench_blobs[SCREEN_BENCH_BLOBS];
static uint32_t bench_blob_count;
static uint64_t bench_starts;
static int64_t bench_now;
static _Alignas(8) unsigned char bench_area[BENCH_AREA];
static _Alignas(8) unsigned char bench_scratch[RUN_OUTPUT_SCRATCH_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL];

static const ev_instance bench_instances[] = {
    {.module = &run_keep_module, .state = &bench_table, .state_bytes = sizeof bench_table},
    {.module = &run_container_module},
    {.module = &run_output_module, .state = &bench_outputs, .state_bytes = sizeof bench_outputs},
    {.module = &run_screen_module, .state = &bench_screen, .state_bytes = sizeof bench_screen},
};

static const ev_subsystem bench_subsystem = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances, .instance_count = 4};

static const ev_kind_ref bench_inputs[] = {
    {RUN_SCREEN_PRESSED, &run_screen_pressed_entry},
    {RUN_BRIEF_READY, &run_brief_ready_entry},
    {RUN_BRIEF_FAILED, &run_brief_failed_entry},
    {RUN_CLONE_FAILED, &run_clone_failed_entry},
    {RUN_CONTAINER_WANTED, &run_container_wanted_entry},
    {RUN_PROC_STARTED, &proc_started_entry},
    {RUN_PROC_OUTPUT_STORED, &proc_output_stored_entry},
    {RUN_PROC_EXITED, &proc_exited_entry},
    {RUN_PROC_KILLED, &proc_killed_entry},
    {RUN_PROC_TIMED_OUT, &proc_timed_out_entry},
    {RUN_PROC_UNKNOWN, &proc_unknown_entry},
    {RUN_PROC_START_REFUSED, &proc_start_refused_entry},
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
        *bytes = strlen(bench_blobs[blob]) & UINT32_MAX;
        return (const unsigned char *)bench_blobs[blob];
    }
    return NULL;
}

bool screen_bench_open(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &bench_subsystem, .module = "run.screen",
                            .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .blobs = bench_blob_of};
    memset(&bench_table, 0, sizeof bench_table);
    memset(&bench_outputs, 0, sizeof bench_outputs);
    memset(&bench_screen, 0, sizeof bench_screen);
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

evtest_rc screen_bench_press(uint8_t button) {
    run_screen_pressed pressed = {.conn = 1u, .button = button};
    return bench_step(RUN_SCREEN_PRESSED, &pressed, sizeof pressed);
}

evtest_rc screen_bench_briefed(uint64_t run_id) {
    run_brief_ready ready = {.run_id = run_id, .bytes = 1u, .issue = RUN_SCREEN_ISSUE};
    memset(ready.base, 'a', sizeof ready.base);
    return bench_step(RUN_BRIEF_READY, &ready, sizeof ready);
}

evtest_rc screen_bench_cloned(uint64_t run_id) {
    run_container_wanted want = {.run_id = run_id, .wall_limit_ms = RUN_SCREEN_WALL_MS};
    evtest_rc briefed = screen_bench_briefed(run_id);
    return briefed == EVTEST_OK ? bench_step(RUN_CONTAINER_WANTED, &want, sizeof want) : briefed;
}

evtest_rc screen_bench_fail(uint16_t kind, uint64_t run_id, uint8_t reason) {
    run_brief_failed brief = {.run_id = run_id, .reason = reason};
    run_clone_failed clone = {.run_id = run_id, .reason = reason};
    if (kind == RUN_BRIEF_FAILED) return bench_step(kind, &brief, sizeof brief);
    return bench_step(RUN_CLONE_FAILED, &clone, sizeof clone);
}

evtest_rc screen_bench_answer(uint16_t kind, uint64_t run_id) {
    proc_started started = {.starts = bench_table.starts, .run_id = run_id, .request_seq = 1u};
    proc_exited exited = {.run_id = run_id, .exit_code = SCREEN_BENCH_CODE, .term_kind = PROC_TERM_EXITED};
    proc_killed killed = {.run_id = run_id, .signal = 15, .reason = PROC_KILL_CANCEL};
    proc_timed_out timed = {.run_id = run_id, .wall_limit_ms = RUN_SCREEN_WALL_MS, .signal = 9};
    proc_unknown unknown = {.run_id = run_id, .request_kind = RUN_PROC_START_WANTED, .reason = PROC_UNKNOWN_LOST_CHILD};
    proc_start_refused refused = {.run_id = run_id, .reason = PROC_REFUSED_BAD_CWD};
    if (kind == RUN_PROC_STARTED) return bench_step(kind, &started, sizeof started);
    if (kind == RUN_PROC_EXITED) return bench_step(kind, &exited, sizeof exited);
    if (kind == RUN_PROC_KILLED) return bench_step(kind, &killed, sizeof killed);
    if (kind == RUN_PROC_TIMED_OUT) return bench_step(kind, &timed, sizeof timed);
    if (kind == RUN_PROC_UNKNOWN) return bench_step(kind, &unknown, sizeof unknown);
    if (kind == RUN_PROC_START_REFUSED) return bench_step(kind, &refused, sizeof refused);
    return EVTEST_ARG;
}

evtest_rc screen_bench_output(uint64_t run_id, uint8_t stream, uint32_t index, const char *text) {
    proc_output_stored stored = {.run_id = run_id, .index = index, .length = strlen(text) & UINT32_MAX, .stream = stream};
    if (bench_blob_count >= SCREEN_BENCH_BLOBS) return EVTEST_ARG;
    bench_blobs[bench_blob_count] = text;
    bench_hash(bench_blob_count, stored.hash);
    bench_blob_count++;
    return bench_step(RUN_PROC_OUTPUT_STORED, &stored, sizeof stored);
}

evtest_rc screen_bench_tick(void) {
    uint64_t seconds = (uint64_t)(bench_now - bench_t0) / BENCH_SECOND;
    clock_tick tick = {.at_s = seconds & UINT32_MAX};
    return bench_step(RUN_CLOCK_TICK, &tick, sizeof tick);
}

evtest_rc screen_bench_restart(void) {
    bench_starts++;
    return evtest_kit_start(&bench_kit, bench_starts, bench_now);
}

const run_view *screen_bench_view(void) {
    return &bench_screen.view;
}

uint32_t screen_bench_kinds(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench_kit.bench, index, &head, &payload) && head.kind == kind) found++;
    }
    return found;
}

bool screen_bench_has(uint16_t kind, const void *payload, uint32_t len) {
    evtest_expect expected = {.kind = kind, .len = len, .payload = payload};
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        if (evtest_output_is(&bench_kit.bench, index, &expected)) return true;
    }
    return false;
}
