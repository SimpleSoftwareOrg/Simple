#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/factory_work/run/run_keep/tests/run_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 4, OPS_MAX = 96, RUN_IDS = 6, TASK_IDS = 3, OP_KINDS = 12, DRAIN_TICKS = 8 };

enum { OP_WANT = 0, OP_TICK = 8, OP_RESTART = 9, OP_STORED = 10 };

typedef evtest_rc (*fuzz_op)(const uint8_t *code);

static uint64_t fuzz_starts;

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t run_of(const uint8_t *code) {
    return code[1] % RUN_IDS + 1u;
}

static evtest_rc op_want(const uint8_t *code) {
    return run_keep_bench_want(run_of(code), code[2] % TASK_IDS + 1u);
}

static evtest_rc op_started(const uint8_t *code) {
    return run_bench_started(run_of(code));
}

static evtest_rc op_output(const uint8_t *code) {
    return run_bench_output(run_of(code), (uint8_t)(code[2] % 2u + 1u), code[3]);
}

static evtest_rc op_exited(const uint8_t *code) {
    return run_bench_end(RUN_PROC_EXITED, run_of(code));
}

static evtest_rc op_killed(const uint8_t *code) {
    return run_bench_end(RUN_PROC_KILLED, run_of(code));
}

static evtest_rc op_timed_out(const uint8_t *code) {
    return run_bench_end(RUN_PROC_TIMED_OUT, run_of(code));
}

static evtest_rc op_unknown(const uint8_t *code) {
    return run_bench_end(RUN_PROC_UNKNOWN, run_of(code));
}

static evtest_rc op_refused(const uint8_t *code) {
    return run_bench_end(RUN_PROC_START_REFUSED, run_of(code));
}

static evtest_rc op_tick(const uint8_t *code) {
    return run_keep_bench_tick(code[2], code[3]);
}

static evtest_rc op_restart(const uint8_t *code) {
    (void)code;
    fuzz_starts++;
    return run_keep_bench_restart(fuzz_starts);
}

static evtest_rc op_stored_start(const uint8_t *code) {
    unsigned char record[PROC_START_WANTED_BYTES + 1u];
    proc_start_wanted start = {.starts = fuzz_starts, .run_id = run_of(code), .corr_id = code[2], .program_bytes = 1,
                               .wall_limit_ms = code[3] == 0u ? UINT32_MAX : code[3]};
    memcpy(record, &start, sizeof start);
    record[sizeof start] = 'a';
    return run_bench_fold_stored(RUN_PROC_START_WANTED, record, sizeof record);
}

static evtest_rc op_stored_kill(const uint8_t *code) {
    proc_kill_wanted kill = {.starts = fuzz_starts, .run_id = run_of(code), .grace_ms = UINT32_MAX, .reason = 0xFF};
    return run_bench_fold_stored(RUN_PROC_KILL_WANTED, &kill, sizeof kill);
}

static const fuzz_op fuzz_ops[OP_KINDS] = {op_want,   op_started, op_output,  op_exited,  op_killed,       op_timed_out,
                                           op_unknown, op_refused, op_tick,    op_restart, op_stored_start, op_stored_kill};

static uint32_t outputs_of(uint16_t kind) {
    uint32_t found = 0;
    ev_head head;
    for (uint32_t index = 0; index < run_bench_count(); index++) {
        if (evtest_output(&run_bench_kit.bench, index, &head, NULL) && head.kind == kind) found++;
    }
    return found;
}

static void check_table(void) {
    const run_table *table = run_bench_table();
    uint32_t seen[RUN_STATE_COUNT] = {0};
    for (uint32_t index = 0; index < RUN_KEEP_SLOTS; index++) {
        const run_slot *slot = &table->slots[index];
        require(slot->state < RUN_STATE_COUNT);
        if (slot->state == RUN_STATE_FREE) continue;
        require(run_keep_find(table, slot->run_id) == slot);
        seen[slot->state]++;
    }
    for (uint32_t state = 0; state < RUN_STATE_COUNT; state++) require(seen[state] == table->counts[state]);
}

static uint32_t counting(void) {
    const run_table *table = run_bench_table();
    uint32_t found = 0;
    for (uint32_t index = 0; index < RUN_KEEP_SLOTS; index++) {
        const run_slot *slot = &table->slots[index];
        bool live = slot->state == RUN_STATE_REQUESTED || slot->state == RUN_STATE_STARTED;
        if (live && slot->fresh == 0u) found++;
    }
    return found;
}

static uint32_t unreported(void) {
    const run_table *table = run_bench_table();
    uint32_t found = 0;
    for (uint32_t index = 0; index < RUN_KEEP_SLOTS; index++) {
        const run_slot *slot = &table->slots[index];
        if (slot->unreported == 0u) continue;
        require(slot->state == RUN_STATE_UNKNOWN);
        found++;
    }
    return found;
}

static void check_tick(uint8_t pick, uint32_t could_expire) {
    if (pick != OP_TICK) return;
    require(outputs_of(RUN_PROC_KILL_WANTED) + outputs_of(RUN_LOST) <= could_expire);
    require(outputs_of(RUN_PROC_KILL_WANTED) <= RUN_KEEP_TICK_MAX && outputs_of(RUN_LOST) <= RUN_KEEP_TICK_MAX);
}

static void check_step(uint8_t pick) {
    uint32_t starts = outputs_of(RUN_PROC_START_WANTED);
    uint32_t refusals = outputs_of(RUN_REFUSED);
    check_table();
    if (pick >= OP_STORED) return;
    require(pick != OP_RESTART || outputs_of(RUN_LOST) <= RUN_KEEP_LOSS_MAX);
    require(starts == 0u || pick == OP_WANT);
    require(pick != OP_WANT || starts + refusals == 1u);
    require(outputs_of(RUN_PROC_KILL_WANTED) == 0u || pick == OP_TICK);
}

static void drain(void) {
    for (uint32_t tick = 0; tick < DRAIN_TICKS; tick++) require(run_keep_bench_tick(UINT32_MAX, 0u) == EVTEST_OK);
    check_table();
    require(run_keep_active(run_bench_table()) == 0u);
    require(unreported() == 0u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t ops = 0;
    require(run_keep_bench_open());
    fuzz_starts = 1u;
    for (size_t offset = 0; offset + OP_BYTES <= size && ops < OPS_MAX; offset += OP_BYTES) {
        uint8_t pick = (uint8_t)(data[offset] % OP_KINDS);
        uint32_t could_expire = counting() + unreported();
        require(fuzz_ops[pick](data + offset) == EVTEST_OK);
        check_tick(pick, could_expire);
        check_step(pick);
        ops++;
    }
    drain();
    return 0;
}
