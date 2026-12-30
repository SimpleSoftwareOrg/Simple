#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/testfit/testfit.h"
#include "systems/factory_work/run/run_discard/tests/discard_bench.h"

enum { BENCH_AREA = 262144, BENCH_STEP = 131072, BENCH_JOURNAL = 2097152, BENCH_SECOND = 1000000, BENCH_LEFT_S = 60 };

enum { BENCH_SCRATCH = RUN_KEEP_SCRATCH_BYTES };

static const int64_t bench_t0 = 1700000000000000;
static evtest_kit bench_kit;
static run_table bench_table;
static run_discard_table bench_state;
static uint64_t bench_starts;
static int64_t bench_now;
static _Alignas(8) unsigned char bench_area[BENCH_AREA];
static _Alignas(16) unsigned char bench_scratch[BENCH_SCRATCH];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL];

static const ev_instance bench_instances[] = {
    {.module = &run_keep_module, .state = &bench_table, .state_bytes = sizeof bench_table},
    {.module = &run_discard_module, .state = &bench_state, .state_bytes = sizeof bench_state},
};

static const ev_subsystem bench_subsystem = {
    .name = "run", .catalog = &factory_run_catalog, .instances = bench_instances,
    .instance_count = sizeof bench_instances / sizeof bench_instances[0]};

static const ev_kind_ref bench_inputs[] = {
    {RUN_DISCARD_WANTED, &run_discard_wanted_entry},
    {RUN_PROC_STARTED, &proc_started_entry},
    {RUN_PROC_EXITED, &proc_exited_entry},
    {RUN_PROC_KILLED, &proc_killed_entry},
    {RUN_PROC_TIMED_OUT, &proc_timed_out_entry},
    {RUN_PROC_UNKNOWN, &proc_unknown_entry},
    {RUN_LOST, &run_lost_entry},
    {RUN_PROC_START_REFUSED, &proc_start_refused_entry},
    {RUN_CLOCK_TICK, &clock_tick_entry},
};

const evtest *discard_bench_view(void) {
    return &bench_kit.bench;
}

bool discard_bench_open(void) {
    evtest_config config = {.system_name = "factory", .subsystem = &bench_subsystem, .module = "run.discard",
                            .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = bench_scratch, .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    memset(&bench_table, 0, sizeof bench_table);
    memset(&bench_state, 0, sizeof bench_state);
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

evtest_rc discard_bench_want(uint64_t run_id) {
    run_discard_wanted want = {.run_id = run_id};
    return bench_step(RUN_DISCARD_WANTED, &want, sizeof want);
}

evtest_rc discard_bench_exit(uint64_t step_id, int32_t code) {
    proc_exited exited = {.run_id = step_id, .exit_code = code, .term_kind = PROC_TERM_EXITED};
    return bench_step(RUN_PROC_EXITED, &exited, sizeof exited);
}

evtest_rc discard_bench_end(uint16_t kind, uint64_t run_id) {
    run_lost lost = {.task_id = 1u, .run_id = run_id, .request_kind = RUN_PROC_START_WANTED,
                     .reason = RUN_LOST_RESTARTED};
    proc_killed killed = {.run_id = run_id, .signal = 15, .reason = PROC_KILL_CANCEL};
    proc_timed_out timed = {.run_id = run_id, .wall_limit_ms = RUN_DISCARD_WALL_MS, .signal = 9};
    proc_unknown unknown = {.run_id = run_id, .request_kind = RUN_PROC_START_WANTED, .reason = PROC_UNKNOWN_LOST_CHILD};
    proc_start_refused refused = {.run_id = run_id, .reason = PROC_REFUSED_BAD_CWD};
    if (kind == RUN_PROC_KILLED) return bench_step(kind, &killed, sizeof killed);
    if (kind == RUN_PROC_TIMED_OUT) return bench_step(kind, &timed, sizeof timed);
    if (kind == RUN_PROC_UNKNOWN) return bench_step(kind, &unknown, sizeof unknown);
    if (kind == RUN_PROC_START_REFUSED) return bench_step(kind, &refused, sizeof refused);
    if (kind == RUN_LOST) return bench_step(kind, &lost, sizeof lost);
    return EVTEST_ARG;
}

evtest_rc discard_bench_restart(void) {
    bench_starts++;
    return evtest_kit_start(&bench_kit, bench_starts, bench_now);
}

const run_discard_table *discard_bench_table(void) {
    return &bench_state;
}

uint64_t discard_bench_step(uint64_t run_id, uint8_t step) {
    for (uint32_t index = 0; index < RUN_DISCARD_SLOTS; index++) {
        const run_discard_slot *slot = &bench_state.slots[index];
        if (slot->state != RUN_DISCARD_WORKING || slot->run_id != run_id) continue;
        return steps_id(slot->seq, testfit_u8(STEPS_DISCARD_FIRST + step));
    }
    return 0;
}

uint32_t discard_bench_kinds(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench_kit.bench, index, &head, &payload) && head.kind == kind) found++;
    }
    return found;
}

bool discard_bench_has(uint16_t kind, const void *payload, uint32_t len) {
    evtest_expect expected = {.kind = kind, .len = len, .payload = payload};
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        if (evtest_output_is(&bench_kit.bench, index, &expected)) return true;
    }
    return false;
}

bool discard_bench_wanted(const void *tail, uint32_t len, run_wanted *fixed) {
    for (uint32_t index = 0; index < evtest_output_count(&bench_kit.bench); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&bench_kit.bench, index, &head, &payload) || head.kind != RUN_WANTED) continue;
        if (head.len != RUN_WANTED_BYTES + len || memcmp(payload + RUN_WANTED_BYTES, tail, len) != 0) continue;
        memcpy(fixed, payload, sizeof *fixed);
        return true;
    }
    return false;
}

evtest_rc discard_bench_refold(void) {
    return evtest_kit_refold(&bench_kit);
}

evtest_rc discard_bench_crowd(void) {
    static run_table full;
    memset(&full, 0, sizeof full);
    full.starts = bench_starts;
    full.counts[RUN_STATE_STARTED] = RUN_KEEP_ACTIVE_MAX;
    for (uint32_t index = 0; index < RUN_KEEP_ACTIVE_MAX; index++) {
        full.slots[index] = (run_slot){.run_id = index + 1u, .state = RUN_STATE_STARTED, .left_s = BENCH_LEFT_S};
    }
    return evtest_kit_preset(&bench_kit, "run.table", &full, sizeof full);
}
