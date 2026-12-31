#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/factory_work/run/run_container/tests/container_bench.h"

enum { BENCH_AREA = 262144, BENCH_STEP = 131072, BENCH_JOURNAL = 2097152, BENCH_SECOND = 1000000, BENCH_RECORD = 256 };

evtest_kit container_bench_kit;

static const int64_t bench_t0 = 1700000000000000;
static run_table bench_table;
static run_ledger_state bench_ledger;
static run_ledger_book bench_book;
static int64_t bench_now;
static int64_t bench_last;
static _Alignas(8) unsigned char bench_area[BENCH_AREA];
static _Alignas(8) unsigned char bench_scratch[RUN_KEEP_SCRATCH_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL];

static const ev_instance bench_instances[] = {
    {.module = &run_keep_module, .state = &bench_table, .state_bytes = sizeof bench_table},
    {.module = &run_ledger_module, .state = &bench_ledger, .state_bytes = sizeof bench_ledger},
    {.module = &run_container_module},
};

static const ev_subsystem bench_subsystem = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances, .instance_count = 3};

static const ev_kind_ref bench_inputs[] = {
    {RUN_CONTAINER_WANTED, &run_container_wanted_entry},
    {RUN_CONTAINER_STOP, &run_container_stop_entry},
    {RUN_PROC_STARTED, &proc_started_entry},
    {RUN_PROC_EXITED, &proc_exited_entry},
    {RUN_PROC_KILLED, &proc_killed_entry},
    {RUN_CLOCK_TICK, &clock_tick_entry},
};

bool container_bench_open(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &bench_subsystem, .module = "run.container",
                            .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    memset(&bench_table, 0, sizeof bench_table);
    memset(&bench_ledger, 0, sizeof bench_ledger);
    bench_now = bench_t0;
    if (evtest_kit_open(&container_bench_kit, &config, &extra, NULL) != EVTEST_OK) return false;
    return evtest_kit_start(&container_bench_kit, 1u, bench_now) == EVTEST_OK;
}

static evtest_rc bench_step(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_now, .stored = false};
    bench_last = bench_now;
    bench_now += BENCH_SECOND;
    return evtest_kit_step(&container_bench_kit, &event);
}

bool container_bench_place(uint64_t run_id, uint8_t place) {
    memset(&bench_book, 0, sizeof bench_book);
    bench_book.used = 1;
    bench_book.rows[0].run_id = run_id;
    bench_book.rows[0].place = place;
    return evtest_kit_preset(&container_bench_kit, "run.ledger", &bench_book, sizeof bench_book) == EVTEST_OK;
}

evtest_rc container_bench_want(uint64_t run_id, uint64_t task_id) {
    run_container_wanted want = {.run_id = run_id, .task_id = task_id, .wall_limit_ms = CONTAINER_BENCH_WALL_MS};
    return bench_step(RUN_CONTAINER_WANTED, &want, sizeof want);
}

evtest_rc container_bench_stop(uint64_t run_id) {
    run_container_stop stop = {.run_id = run_id};
    return bench_step(RUN_CONTAINER_STOP, &stop, sizeof stop);
}

evtest_rc container_bench_answer(uint16_t kind, uint64_t run_id) {
    proc_started started = {.starts = bench_table.starts, .run_id = run_id, .request_seq = 1};
    proc_exited exited = {.run_id = run_id, .term_kind = PROC_TERM_EXITED};
    proc_killed killed = {.run_id = run_id, .signal = 15, .reason = PROC_KILL_CANCEL};
    if (kind == RUN_PROC_STARTED) return bench_step(kind, &started, sizeof started);
    if (kind == RUN_PROC_EXITED) return bench_step(kind, &exited, sizeof exited);
    if (kind == RUN_PROC_KILLED) return bench_step(kind, &killed, sizeof killed);
    return EVTEST_ARG;
}

evtest_rc container_bench_tick(uint32_t missed, uint32_t at_s) {
    clock_tick tick = {.missed = missed, .at_s = at_s, .asked_s = at_s};
    return bench_step(RUN_CLOCK_TICK, &tick, sizeof tick);
}

evtest_rc container_bench_restart(uint64_t starts) {
    bench_last = bench_now;
    bench_now += BENCH_SECOND;
    return evtest_kit_start(&container_bench_kit, starts, bench_last);
}

const run_table *container_bench_table(void) {
    return &bench_table;
}

const run_slot *container_bench_slot(uint64_t run_id) {
    static const run_slot none;
    const run_slot *slot = run_keep_find(&bench_table, run_id);
    return slot != NULL ? slot : &none;
}

uint32_t container_bench_count(void) {
    return evtest_output_count(&container_bench_kit.bench);
}

bool container_bench_is(uint32_t index, uint16_t kind, const void *payload, uint32_t len) {
    evtest_expect expected = {.kind = kind, .len = len, .payload = payload};
    return evtest_output_is(&container_bench_kit.bench, index, &expected);
}

bool container_bench_wanted_is(uint32_t index, const run_wanted *want, const char *tail) {
    unsigned char record[BENCH_RECORD];
    uint32_t tail_bytes = (uint32_t)want->program_bytes + want->cwd_bytes + want->args_bytes;
    memcpy(record, want, sizeof *want);
    memcpy(record + sizeof *want, tail, tail_bytes);
    return container_bench_is(index, RUN_WANTED, record, testfit_u32(sizeof *want + tail_bytes));
}

bool container_bench_start_is(uint32_t index, const run_wanted *want, const char *tail) {
    unsigned char record[BENCH_RECORD];
    uint32_t tail_bytes = (uint32_t)want->program_bytes + want->cwd_bytes + want->args_bytes;
    proc_start_wanted start = {.starts = bench_table.starts, .run_id = want->run_id, .corr_id = want->task_id,
                               .deadline_us = bench_last + (int64_t)want->wall_limit_ms * 1000,
                               .wall_limit_ms = want->wall_limit_ms, .arg_count = want->arg_count,
                               .program_bytes = want->program_bytes, .cwd_bytes = want->cwd_bytes,
                               .args_bytes = want->args_bytes, .stream_mask = want->stream_mask};
    memcpy(record, &start, sizeof start);
    memcpy(record + sizeof start, tail, tail_bytes);
    return container_bench_is(index, RUN_PROC_START_WANTED, record, testfit_u32(sizeof start + tail_bytes));
}
