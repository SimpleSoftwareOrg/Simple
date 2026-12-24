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

bool pull_bench_open(void);
const evtest *pull_bench_view(void);
evtest_rc pull_bench_published(uint64_t run_id, uint32_t issue, uint32_t pull);
evtest_idle pull_bench_idle(void);
evtest_rc pull_bench_tick(uint32_t missed, uint32_t at_s);
bool pull_bench_asks_after(uint32_t wait_s);
evtest_rc pull_bench_live(uint64_t run_id);
evtest_rc pull_bench_output(uint64_t step_id, const char *text);
evtest_rc pull_bench_output_stream(uint64_t step_id, uint8_t stream, uint32_t index, const char *text);
evtest_rc pull_bench_exit(uint64_t step_id, int32_t code, uint32_t chunks);
evtest_rc pull_bench_end(uint16_t kind, uint64_t step_id);
evtest_rc pull_bench_seen(uint64_t run_id, uint32_t pull, uint8_t state);
evtest_rc pull_bench_restart(void);
evtest_rc pull_bench_refold(void);
uint64_t pull_bench_asking_step(void);
uint64_t pull_bench_step_of(uint64_t run_id);
const run_pull_table *pull_bench_table(void);
const run_pull_slot *pull_bench_slot(uint64_t run_id);
const run_table *pull_bench_runs(void);
uint32_t pull_bench_kinds(uint16_t kind);
bool pull_bench_has(uint16_t kind, const void *payload, uint32_t len);
bool pull_bench_wanted(const void *tail, uint32_t len, run_wanted *fixed);

#endif
