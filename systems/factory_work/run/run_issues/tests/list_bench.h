#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_ISSUES_TESTS_LIST_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_ISSUES_TESTS_LIST_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_issues/run_issues.h"
#include "systems/factory_work/run/run_keep/run_keep.h"

bool list_bench_open(void);
const evtest *list_bench_view(void);
evtest_rc list_bench_start(void);
evtest_rc list_bench_ask(void);
evtest_rc list_bench_output(uint64_t step_id, uint8_t stream, const char *text);
evtest_rc list_bench_exit(uint64_t step_id, int32_t code, uint32_t chunks);
evtest_rc list_bench_end(uint16_t kind, uint64_t step_id);
evtest_rc list_bench_refold(void);
const run_issues_book *list_bench_book(void);
uint32_t list_bench_kinds(uint16_t kind);
bool list_bench_failed(uint8_t reason);
bool list_bench_wanted(run_wanted *want, const char *tail);

#endif
