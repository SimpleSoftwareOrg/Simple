#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_KEEP_TESTS_RUN_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_KEEP_TESTS_RUN_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_keep/run_keep.h"

enum {
    RUN_BENCH_TAIL_BYTES = 20,
    RUN_BENCH_WANT_BYTES = RUN_WANTED_BYTES + RUN_BENCH_TAIL_BYTES,
    RUN_BENCH_START_BYTES = PROC_START_WANTED_BYTES + RUN_BENCH_TAIL_BYTES,
    RUN_BENCH_WALL_MS = 1000,
    RUN_BENCH_TEXT_BYTES = 160,
    RUN_BENCH_DEADLINE_S = 9
};

extern evtest_kit run_bench_kit;

bool run_bench_open(void);
const evtest *run_bench_view(void);
evtest_rc run_bench_want(uint64_t run_id, uint64_t task_id);
typedef struct run_bench_ask {
    uint64_t run_id;
    uint64_t task_id;
    const char *program;
    const char *folder;
} run_bench_ask;

evtest_rc run_bench_project(uint64_t run_id, uint32_t project);
evtest_rc run_bench_program(const run_bench_ask *ask);
bool run_bench_asked(char *into, uint32_t room);
evtest_rc run_bench_started(uint64_t run_id);
evtest_rc run_bench_output(uint64_t run_id, uint8_t stream, uint32_t index);
evtest_rc run_bench_end(uint16_t kind, uint64_t run_id);
evtest_idle run_bench_idle(void);
evtest_rc run_bench_tick(uint32_t missed, uint32_t at_s);
evtest_rc run_bench_restart(uint64_t starts);
evtest_rc run_bench_fold_stored(uint16_t kind, const void *payload, uint32_t len);
const run_table *run_bench_table(void);
const run_slot *run_bench_slot(uint64_t run_id);
uint32_t run_bench_count(void);
bool run_bench_is(uint32_t index, uint16_t kind, const void *payload, uint32_t len);
bool run_bench_start_is(uint32_t index, uint64_t run_id, uint64_t task_id);
bool run_bench_wake_is(uint32_t index, uint32_t after_s, uint32_t from_s);

#endif
