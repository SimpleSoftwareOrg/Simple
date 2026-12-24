#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_RESULT_TESTS_RESULT_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_RESULT_TESTS_RESULT_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_result/run_result.h"

enum { RESULT_BENCH_BLOBS = 16, RESULT_BENCH_TASK = 3, RESULT_BENCH_RUN_PAST_TASK = 4 };

typedef struct result_bench_piece {
    uint8_t stream;
    uint32_t index;
    const void *bytes;
    size_t len;
} result_bench_piece;

bool result_bench_open(void);
const evtest *result_bench_view(void);
void result_bench_steps(uint8_t harvest, uint8_t scan);
evtest_rc result_bench_ended(uint64_t run_id);
evtest_rc result_bench_cut_short(uint64_t run_id, uint8_t cause);
evtest_rc result_bench_cut_short_of(uint64_t run_id, uint64_t task_id);
evtest_rc result_bench_step_exit(uint64_t step_id, int32_t code);
evtest_rc result_bench_output(uint64_t run_id, result_bench_piece piece);
evtest_rc result_bench_exit(uint64_t run_id, int32_t code, bool cut);
evtest_rc result_bench_scanned(uint64_t run_id, int32_t code);
evtest_rc result_bench_end(uint16_t kind, uint64_t run_id);
evtest_rc result_bench_lost_scan(uint64_t run_id);
evtest_rc result_bench_deadline(uint64_t run_id);
evtest_rc result_bench_overdue(uint64_t step_id);
evtest_rc result_bench_restart(void);
evtest_rc result_bench_tick(uint32_t seconds);
uint32_t result_bench_wakes(void);
evtest_rc result_bench_want_of(uint64_t step_id);
evtest_rc result_bench_refused_step(uint64_t step_id, uint8_t reason);
evtest_rc result_bench_other_end(uint16_t kind, uint64_t step_id);
void result_bench_forget(void);
const run_result_table *result_bench_table(void);
uint32_t result_bench_kinds(uint16_t kind);
bool result_bench_ready(run_patch_ready *fixed, char *rows, size_t cap);
bool result_bench_answers(run_report_read *told);
bool result_bench_failed(run_patch_failed *failed);
bool result_bench_wanted(run_wanted *fixed, char *tail, size_t cap);

#endif
