#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_keep/tests/run_bench.h"

enum { BENCH_AREA = 16384, BENCH_STEP = 8192, BENCH_JOURNAL = 262144, BENCH_SECOND = 1000000 };

evtest_kit run_bench_kit;

static const int64_t bench_t0 = 1700000000000000;
static run_table bench_table;
static int64_t bench_now;
static int64_t bench_last;
static _Alignas(8) unsigned char bench_area[BENCH_AREA];
static _Alignas(8) unsigned char bench_scratch[RUN_KEEP_SCRATCH_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL];
static const char bench_tail[RUN_BENCH_TAIL_BYTES] = "agentwork/1--task=1";

static const ev_instance bench_instances[] = {
    {.module = &run_keep_module, .state = &bench_table, .state_bytes = sizeof bench_table},
};

static const ev_subsystem bench_subsystem = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances, .instance_count = 1};

static const ev_kind_ref bench_inputs[] = {
    {RUN_WANTED, &run_wanted_entry},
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

const evtest *run_bench_view(void) {
    return &run_bench_kit.bench;
}

bool run_bench_open(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &bench_subsystem, .module = "run.keep",
                            .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    memset(&bench_table, 0, sizeof bench_table);
    bench_now = bench_t0;
    if (evtest_kit_open(&run_bench_kit, &config, &extra, NULL) != EVTEST_OK) return false;
    return evtest_kit_start(&run_bench_kit, 1u, bench_now) == EVTEST_OK;
}

static evtest_rc bench_step(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_now, .stored = false};
    bench_last = bench_now;
    bench_now += BENCH_SECOND;
    return evtest_kit_step(&run_bench_kit, &event);
}

evtest_rc run_bench_fold_stored(uint16_t kind, const void *payload, uint32_t len) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = bench_now, .stored = true};
    return evtest_kit_fold(&run_bench_kit, &event);
}

evtest_rc run_bench_want(uint64_t run_id, uint64_t task_id) {
    unsigned char record[RUN_BENCH_WANT_BYTES];
    run_wanted want = {.run_id = run_id, .task_id = task_id, .wall_limit_ms = RUN_BENCH_WALL_MS, .arg_count = 1,
                       .program_bytes = 5, .cwd_bytes = 6, .args_bytes = 9, .stream_mask = 3};
    memcpy(record, &want, sizeof want);
    memcpy(record + sizeof want, bench_tail, RUN_BENCH_TAIL_BYTES);
    return bench_step(RUN_WANTED, record, sizeof record);
}

evtest_rc run_bench_started(uint64_t run_id) {
    proc_started started = {.starts = bench_table.starts, .run_id = run_id, .request_seq = 1};
    return bench_step(RUN_PROC_STARTED, &started, sizeof started);
}

evtest_rc run_bench_output(uint64_t run_id, uint8_t stream, uint32_t index) {
    proc_output_stored stored = {.run_id = run_id, .index = index, .length = 1, .stream = stream};
    return bench_step(RUN_PROC_OUTPUT_STORED, &stored, sizeof stored);
}

evtest_rc run_bench_end(uint16_t kind, uint64_t run_id) {
    run_lost lost = {.task_id = 1u, .run_id = run_id, .request_kind = RUN_PROC_START_WANTED,
                     .reason = RUN_LOST_RESTARTED};
    proc_exited exited = {.run_id = run_id, .term_kind = PROC_TERM_EXITED};
    proc_killed killed = {.run_id = run_id, .reason = PROC_KILL_CANCEL};
    proc_timed_out timed = {.run_id = run_id, .wall_limit_ms = RUN_BENCH_WALL_MS};
    proc_unknown unknown = {.run_id = run_id, .reason = PROC_UNKNOWN_AGAIN};
    proc_start_refused refused = {.run_id = run_id, .reason = PROC_REFUSED_AT_LIMIT};
    if (kind == RUN_PROC_EXITED) return bench_step(kind, &exited, sizeof exited);
    if (kind == RUN_PROC_KILLED) return bench_step(kind, &killed, sizeof killed);
    if (kind == RUN_PROC_TIMED_OUT) return bench_step(kind, &timed, sizeof timed);
    if (kind == RUN_PROC_UNKNOWN) return bench_step(kind, &unknown, sizeof unknown);
    if (kind == RUN_PROC_START_REFUSED) return bench_step(kind, &refused, sizeof refused);
    if (kind == RUN_LOST) return bench_step(kind, &lost, sizeof lost);
    return EVTEST_ARG;
}

evtest_idle run_bench_idle(void) {
    evtest_idle_clock clock = {.time_us = bench_now, .tick_kind = RUN_CLOCK_TICK, .wake_kind = RUN_CLOCK_WAKE};
    return evtest_kit_idle(&run_bench_kit, &clock);
}

evtest_rc run_bench_tick(uint32_t missed, uint32_t at_s) {
    clock_tick tick = {.missed = missed, .at_s = at_s, .asked_s = at_s};
    return bench_step(RUN_CLOCK_TICK, &tick, sizeof tick);
}

evtest_rc run_bench_restart(uint64_t starts) {
    bench_last = bench_now;
    bench_now += BENCH_SECOND;
    return evtest_kit_start(&run_bench_kit, starts, bench_last);
}

const run_table *run_bench_table(void) {
    return &bench_table;
}

const run_slot *run_bench_slot(uint64_t run_id) {
    static const run_slot none;
    const run_slot *slot = run_keep_find(&bench_table, run_id);
    return slot != NULL ? slot : &none;
}

uint32_t run_bench_count(void) {
    return evtest_output_count(&run_bench_kit.bench);
}

bool run_bench_is(uint32_t index, uint16_t kind, const void *payload, uint32_t len) {
    evtest_expect expected = {.kind = kind, .len = len, .payload = payload};
    return evtest_output_is(&run_bench_kit.bench, index, &expected);
}

bool run_bench_start_is(uint32_t index, uint64_t run_id, uint64_t task_id) {
    unsigned char record[RUN_BENCH_START_BYTES];
    proc_start_wanted start = {.starts = bench_table.starts, .run_id = run_id, .corr_id = task_id,
                               .deadline_us = bench_last + (int64_t)RUN_BENCH_WALL_MS * 1000,
                               .wall_limit_ms = RUN_BENCH_WALL_MS, .arg_count = 1, .program_bytes = 5,
                               .cwd_bytes = 6, .args_bytes = 9, .stream_mask = 3};
    memcpy(record, &start, sizeof start);
    memcpy(record + sizeof start, bench_tail, RUN_BENCH_TAIL_BYTES);
    return run_bench_is(index, RUN_PROC_START_WANTED, record, sizeof record);
}

bool run_bench_wake_is(uint32_t index, uint32_t after_s, uint32_t from_s) {
    clock_wake wake = {.after_s = after_s, .from_s = from_s};
    return run_bench_is(index, RUN_CLOCK_WAKE, &wake, sizeof wake);
}
