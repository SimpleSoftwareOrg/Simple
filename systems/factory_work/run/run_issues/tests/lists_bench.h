#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_ISSUES_TESTS_LISTS_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_ISSUES_TESTS_LISTS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_issues/run_issues.h"

bool lists_bench_open(void);
const evtest *lists_bench_view(void);
evtest_rc lists_bench_start(void);
evtest_rc lists_bench_ask(uint32_t project);
evtest_rc lists_bench_output(uint64_t step_id, uint8_t stream, const char *text);
evtest_rc lists_bench_exit(uint64_t step_id, int32_t code, uint32_t chunks);
evtest_rc lists_bench_end(uint16_t kind, uint64_t step_id);
evtest_rc lists_bench_refold(void);
const run_issues_book *lists_bench_book(uint32_t project);
evtest_rc lists_bench_cut(uint64_t step_id, uint32_t chunks, uint8_t cut);
evtest_rc lists_bench_older_end(uint64_t step_id);
uint32_t lists_bench_kinds(uint16_t kind);
bool lists_bench_answer(run_project_issues *event);
bool lists_bench_wanted(run_wanted *want, const char *tail);

#endif
