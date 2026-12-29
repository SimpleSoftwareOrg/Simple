#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_ISSUES_TESTS_LISTS_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_ISSUES_TESTS_LISTS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_issues/run_issues.h"

__attribute__((warn_unused_result)) bool lists_bench_open(void);
__attribute__((warn_unused_result)) const evtest *lists_bench_view(void);
__attribute__((warn_unused_result)) evtest_rc lists_bench_start(void);
__attribute__((warn_unused_result)) evtest_rc lists_bench_ask(uint32_t project);
__attribute__((warn_unused_result)) evtest_rc lists_bench_output(uint64_t step_id, uint8_t stream, const char *text);
__attribute__((warn_unused_result)) evtest_rc lists_bench_exit(uint64_t step_id, int32_t code, uint32_t chunks);
__attribute__((warn_unused_result)) evtest_rc lists_bench_end(uint16_t kind, uint64_t step_id);
__attribute__((warn_unused_result)) evtest_rc lists_bench_refold(void);
__attribute__((warn_unused_result)) const run_issues_book *lists_bench_book(uint32_t project);
__attribute__((warn_unused_result)) evtest_rc lists_bench_cut(uint64_t step_id, uint32_t chunks, uint8_t cut);
__attribute__((warn_unused_result)) evtest_rc lists_bench_older_end(uint64_t step_id);
__attribute__((warn_unused_result)) uint32_t lists_bench_kinds(uint16_t kind);
__attribute__((warn_unused_result)) bool lists_bench_answer(run_project_issues *event);
__attribute__((warn_unused_result)) bool lists_bench_wanted(run_wanted *want, const char *tail);

#endif
