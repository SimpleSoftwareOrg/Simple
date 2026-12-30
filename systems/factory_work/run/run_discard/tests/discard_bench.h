#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_DISCARD_TESTS_DISCARD_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_DISCARD_TESTS_DISCARD_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_discard/run_discard.h"
#include "systems/factory_work/run/run_keep/run_keep.h"

__attribute__((warn_unused_result)) bool discard_bench_open(void);
__attribute__((warn_unused_result)) const evtest *discard_bench_view(void);
__attribute__((warn_unused_result)) evtest_rc discard_bench_want(uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc discard_bench_exit(uint64_t step_id, int32_t code);
__attribute__((warn_unused_result)) evtest_rc discard_bench_end(uint16_t kind, uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc discard_bench_restart(void);
__attribute__((warn_unused_result)) evtest_rc discard_bench_refold(void);
__attribute__((warn_unused_result)) evtest_rc discard_bench_crowd(void);
__attribute__((warn_unused_result)) const run_discard_table *discard_bench_table(void);
__attribute__((warn_unused_result)) uint64_t discard_bench_step(uint64_t run_id, uint8_t step);
__attribute__((warn_unused_result)) uint32_t discard_bench_kinds(uint16_t kind);
__attribute__((warn_unused_result)) bool discard_bench_has(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool discard_bench_wanted(const void *tail, uint32_t len, run_wanted *fixed);

#endif
