#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_PUBLISH_TESTS_PUBLISH_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_PUBLISH_TESTS_PUBLISH_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"
#include "systems/factory_work/run/run_publish/run_publish.h"

enum {
    PUBLISH_BENCH_BLOBS = 32,
    PUBLISH_BENCH_RUN = 1000,
    PUBLISH_BENCH_ISSUE = 576,
    PUBLISH_BENCH_SYSTEM = 1,
    PUBLISH_BENCH_TITLE = 25,
    PUBLISH_BENCH_MESSAGE_FILL = 0xab,
    PUBLISH_BENCH_REQUEST_FILL = 0xcd,
    PUBLISH_BENCH_TIP_ROOM = 2 * (RUN_RESULT_HEX + 1) + 1
};

extern const char publish_bench_title[PUBLISH_BENCH_TITLE];
extern const char publish_bench_base[RUN_RESULT_HEX + 1];

__attribute__((warn_unused_result)) bool publish_bench_open(void);
__attribute__((warn_unused_result)) const evtest *publish_bench_view(void);
__attribute__((warn_unused_result)) run_publish_wanted publish_bench_order(uint64_t run_id, const char *patch);
void publish_bench_report(run_publish_wanted *want, const char *text);
__attribute__((warn_unused_result)) evtest_rc publish_bench_want(const run_publish_wanted *want);
void publish_bench_row(const run_publish_wanted *want, run_ledger_row *row);
__attribute__((warn_unused_result)) evtest_rc publish_bench_want_as(const run_publish_wanted *want, const run_ledger_row *row);
__attribute__((warn_unused_result)) evtest_rc publish_bench_exit(uint64_t run_id, int32_t code, uint32_t chunks);
__attribute__((warn_unused_result)) evtest_rc publish_bench_signaled(uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc publish_bench_end(uint16_t kind, uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc publish_bench_output(uint64_t run_id, const void *bytes, size_t len);
__attribute__((warn_unused_result)) evtest_rc publish_bench_same(uint64_t run_id);
__attribute__((warn_unused_result)) proc_output_stored publish_bench_piece(uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc publish_bench_store(const proc_output_stored *stored);
__attribute__((warn_unused_result)) evtest_rc publish_bench_cut(uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc publish_bench_found(uint8_t step);
__attribute__((warn_unused_result)) const char *publish_bench_tip(char *lines, const char *tip, const char *parent);
__attribute__((warn_unused_result)) evtest_rc publish_bench_asked(uint8_t step);
__attribute__((warn_unused_result)) evtest_rc publish_bench_stored(uint64_t step_id, uint8_t outcome, uint8_t fill);
__attribute__((warn_unused_result)) evtest_rc publish_bench_restart(void);
__attribute__((warn_unused_result)) const run_publish_table *publish_bench_table(void);
__attribute__((warn_unused_result)) uint64_t publish_bench_seq(void);
__attribute__((warn_unused_result)) uint32_t publish_bench_kinds(uint16_t kind);
__attribute__((warn_unused_result)) bool publish_bench_has(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool publish_bench_wanted(const void *tail, uint32_t len, run_wanted *fixed);
__attribute__((warn_unused_result)) bool publish_bench_part(const void *text, uint32_t len);

#endif
