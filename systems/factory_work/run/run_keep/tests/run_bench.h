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

__attribute__((warn_unused_result)) bool run_keep_bench_open(void);
__attribute__((warn_unused_result)) const evtest *run_bench_view(void);
__attribute__((warn_unused_result)) evtest_rc run_keep_bench_want(uint64_t run_id, uint64_t task_id);
typedef struct run_bench_ask {
    uint64_t run_id;
    uint64_t task_id;
    const char *program;
    const char *folder;
} run_bench_ask;

__attribute__((warn_unused_result)) evtest_rc run_bench_project(uint64_t run_id, uint32_t project);
__attribute__((warn_unused_result)) evtest_rc run_bench_program(const run_bench_ask *ask);
__attribute__((warn_unused_result)) bool run_bench_asked(char *into, uint32_t room);
__attribute__((warn_unused_result)) evtest_rc run_bench_started(uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc run_bench_output(uint64_t run_id, uint8_t stream, uint32_t index);
__attribute__((warn_unused_result)) evtest_rc run_bench_end(uint16_t kind, uint64_t run_id);
__attribute__((warn_unused_result)) evtest_idle run_bench_idle(void);
__attribute__((warn_unused_result)) evtest_rc run_keep_bench_tick(uint32_t missed, uint32_t at_s);
__attribute__((warn_unused_result)) evtest_rc run_keep_bench_restart(uint64_t starts);
__attribute__((warn_unused_result)) evtest_rc run_bench_fold_stored(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) const run_table *run_bench_table(void);
__attribute__((warn_unused_result)) const run_slot *run_bench_slot(uint64_t run_id);
__attribute__((warn_unused_result)) uint32_t run_bench_count(void);
__attribute__((warn_unused_result)) bool run_bench_is(uint32_t index, uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool run_bench_start_is(uint32_t index, uint64_t run_id, uint64_t task_id);
__attribute__((warn_unused_result)) bool run_bench_wake_is(uint32_t index, uint32_t after_s, uint32_t from_s);

#endif
