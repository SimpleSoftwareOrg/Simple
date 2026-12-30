#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_TESTS_SCREEN_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_SCREEN_TESTS_SCREEN_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_issues/run_issues.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"
#include "systems/factory_work/run/run_output/run_output.h"
#include "systems/factory_work/run/run_screen/run_screen.h"

enum { SCREEN_BENCH_BLOBS = 24, SCREEN_BENCH_ISSUE = 576, SCREEN_BENCH_WALL_MS = 3600000 };

__attribute__((warn_unused_result)) bool screen_bench_open(void);
__attribute__((warn_unused_result)) evtest_rc screen_bench_step(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) evtest_rc screen_bench_reply(const run_answered *event);
__attribute__((warn_unused_result)) evtest_rc screen_bench_run(uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc screen_bench_listed(void);
void screen_bench_wait(uint32_t seconds);
__attribute__((warn_unused_result)) int64_t screen_bench_time(void);
__attribute__((warn_unused_result)) const run_issues_book *screen_bench_issues(void);
__attribute__((warn_unused_result)) evtest_rc screen_bench_begin(uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc screen_bench_started(uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc screen_bench_ended(uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc screen_bench_ready(uint64_t run_id, const char *rows);
__attribute__((warn_unused_result)) evtest_rc screen_bench_guarded(uint64_t run_id, uint32_t files, const char *rows);
__attribute__((warn_unused_result)) evtest_rc screen_bench_patch(uint64_t run_id, const char *text);
__attribute__((warn_unused_result)) evtest_rc screen_bench_said(uint64_t run_id, core_str_t text);
void screen_bench_tamper(const char *text);
__attribute__((warn_unused_result)) evtest_rc screen_bench_show(uint64_t run_id, uint32_t part, uint8_t what);
__attribute__((warn_unused_result)) evtest_rc screen_bench_output(uint64_t run_id, uint8_t stream, uint32_t index, const char *text);
__attribute__((warn_unused_result)) evtest_rc screen_bench_tick(void);
__attribute__((warn_unused_result)) evtest_rc screen_bench_refold(void);
__attribute__((warn_unused_result)) uint32_t screen_bench_wakes(void);
__attribute__((warn_unused_result)) bool screen_bench_wakes_after(uint32_t seconds);
__attribute__((warn_unused_result)) evtest_rc screen_bench_restart(void);
__attribute__((warn_unused_result)) const run_ledger_book *screen_bench_ledger(void);
__attribute__((warn_unused_result)) const run_view *screen_bench_view(void);
__attribute__((warn_unused_result)) uint32_t screen_bench_kinds(uint16_t kind);
__attribute__((warn_unused_result)) bool screen_bench_has(uint16_t kind, const void *payload, uint32_t len);

#endif
