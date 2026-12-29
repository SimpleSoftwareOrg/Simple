#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_CONTAINER_TESTS_CONTAINER_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_CONTAINER_TESTS_CONTAINER_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_container/run_container.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"

enum { CONTAINER_BENCH_WALL_MS = 60000 };

extern evtest_kit container_bench_kit;

__attribute__((warn_unused_result)) bool container_bench_open(void);
__attribute__((warn_unused_result)) bool container_bench_place(uint64_t run_id, uint8_t place);
__attribute__((warn_unused_result)) evtest_rc container_bench_want(uint64_t run_id, uint64_t task_id);
__attribute__((warn_unused_result)) evtest_rc container_bench_stop(uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc container_bench_answer(uint16_t kind, uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc container_bench_tick(uint32_t missed, uint32_t at_s);
__attribute__((warn_unused_result)) evtest_rc container_bench_restart(uint64_t starts);
__attribute__((warn_unused_result)) const run_table *container_bench_table(void);
__attribute__((warn_unused_result)) const run_slot *container_bench_slot(uint64_t run_id);
__attribute__((warn_unused_result)) uint32_t container_bench_count(void);
__attribute__((warn_unused_result)) bool container_bench_is(uint32_t index, uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool container_bench_wanted_is(uint32_t index, const run_wanted *want, const char *tail);
__attribute__((warn_unused_result)) bool container_bench_start_is(uint32_t index, const run_wanted *want, const char *tail);

#endif
