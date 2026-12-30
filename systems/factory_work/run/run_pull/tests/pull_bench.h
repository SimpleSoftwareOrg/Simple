#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_PULL_TESTS_PULL_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_PULL_TESTS_PULL_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_pull/run_pull.h"
#include "systems/factory_work/run/steps/steps.h"

enum { PULL_BENCH_BLOBS = 64 };

__attribute__((warn_unused_result)) bool pull_bench_open(void);
__attribute__((warn_unused_result)) const evtest *pull_bench_view(void);
__attribute__((warn_unused_result)) evtest_rc pull_bench_published(uint64_t run_id, uint32_t issue, uint32_t pull);
__attribute__((warn_unused_result)) evtest_idle pull_bench_idle(void);
__attribute__((warn_unused_result)) evtest_rc pull_bench_tick(uint32_t missed, uint32_t at_s);
__attribute__((warn_unused_result)) bool pull_bench_asks_after(uint32_t wait_s);
__attribute__((warn_unused_result)) evtest_rc pull_bench_live(uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc pull_bench_output(uint64_t step_id, const char *text);
__attribute__((warn_unused_result)) evtest_rc pull_bench_output_stream(uint64_t step_id, uint8_t stream, uint32_t index, const char *text);
__attribute__((warn_unused_result)) evtest_rc pull_bench_exit(uint64_t step_id, int32_t code, uint32_t chunks);
__attribute__((warn_unused_result)) evtest_rc pull_bench_end(uint16_t kind, uint64_t step_id);
__attribute__((warn_unused_result)) evtest_rc pull_bench_seen(uint64_t run_id, uint32_t pull, uint8_t state);
__attribute__((warn_unused_result)) evtest_rc pull_bench_restart(void);
__attribute__((warn_unused_result)) evtest_rc pull_bench_refold(void);
__attribute__((warn_unused_result)) uint64_t pull_bench_asking_step(void);
__attribute__((warn_unused_result)) uint64_t pull_bench_step_of(uint64_t run_id);
__attribute__((warn_unused_result)) const run_pull_table *pull_bench_table(void);
__attribute__((warn_unused_result)) const run_pull_slot *pull_bench_slot(uint64_t run_id);
__attribute__((warn_unused_result)) const run_table *pull_bench_runs(void);
__attribute__((warn_unused_result)) uint32_t pull_bench_kinds(uint16_t kind);
__attribute__((warn_unused_result)) bool pull_bench_has(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool pull_bench_wanted(const void *tail, uint32_t len, run_wanted *fixed);

#endif
