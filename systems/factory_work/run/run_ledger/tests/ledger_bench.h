#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_LEDGER_TESTS_LEDGER_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_LEDGER_TESTS_LEDGER_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"

enum {
    LEDGER_BENCH_TASK = 3,
    LEDGER_BENCH_ISSUE = 303,
    LEDGER_BENCH_PATCH_BYTES = 1234,
    LEDGER_BENCH_ADDED = 10,
    LEDGER_BENCH_REMOVED = 2,
    LEDGER_BENCH_FILES = 3,
    LEDGER_BENCH_PULL = 42,
    LEDGER_BENCH_TOTAL = 10,
    LEDGER_BENCH_PASSED = 8,
    LEDGER_BENCH_FAILED = 1,
    LEDGER_BENCH_PATCH_FILL = 0x11,
    LEDGER_BENCH_REPORT_FILL = 0x22
};

__attribute__((warn_unused_result)) bool ledger_bench_open(void);
__attribute__((warn_unused_result)) const run_ledger_book *ledger_bench_book(void);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_fold(uint16_t kind, const void *payload, uint32_t len, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_fold_stored(uint16_t kind, const void *payload, uint32_t len, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_refold(void);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_answered(uint64_t run_id, uint32_t issue, uint8_t verb, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_follows(uint64_t run_id, uint64_t parent, uint8_t tries, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_reply(uint64_t run_id, uint8_t verb, uint8_t answer, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_brief_wanted(uint64_t run_id, uint32_t wall_limit_ms, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_titled(uint64_t run_id, const char *title, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_clone_based(uint64_t run_id, const char *base, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_proc_started(uint64_t run_id, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_brief_failed(uint64_t run_id, uint8_t reason, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_clone_failed(uint64_t run_id, uint8_t reason, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_usage(uint64_t run_id, const uint64_t *tokens, uint64_t cost, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_ended(uint64_t run_id, int32_t exit_code, uint8_t outcome, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_patch_ready(uint64_t run_id, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_patch_failed(uint64_t run_id, uint8_t reason, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_publish_wanted(uint64_t run_id, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_published(uint64_t run_id, uint32_t pull, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_publish_failed(uint64_t run_id, uint8_t reason, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_pull_seen(uint64_t run_id, uint8_t state, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_report_read(uint64_t run_id, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_pull_merge(uint64_t run_id, uint8_t merge, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_discard_wanted(uint64_t run_id, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc ledger_bench_discarded(uint64_t run_id, uint8_t reason, int64_t time_us);

#endif
