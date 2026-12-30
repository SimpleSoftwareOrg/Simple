#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_BRIEF_TESTS_BRIEF_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_BRIEF_TESTS_BRIEF_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_brief/run_brief.h"
#include "systems/factory_work/run/run_clone/run_clone.h"
#include "systems/factory_work/run/run_container/run_container.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"

enum {
    BRIEF_BENCH_BLOBS = 16,
    BRIEF_BENCH_TASK = 3,
    BRIEF_BENCH_WALL = 3600000,
    BRIEF_BENCH_ISSUE = 42,
    BRIEF_BENCH_SYSTEM = 1,
    BRIEF_BENCH_HASH_FILL = 0xab
};

__attribute__((warn_unused_result)) bool brief_bench_open(void);
__attribute__((warn_unused_result)) const evtest *brief_bench_view(void);
__attribute__((warn_unused_result)) bool brief_bench_steps(uint64_t run_id, uint16_t steps);
__attribute__((warn_unused_result)) evtest_rc brief_bench_want(uint64_t run_id, uint32_t issue);
__attribute__((warn_unused_result)) evtest_rc brief_bench_follows(uint64_t run_id, const char *base, const void *note, size_t len);
__attribute__((warn_unused_result)) evtest_rc brief_bench_exit(uint64_t run_id, int32_t code, uint32_t chunks);
__attribute__((warn_unused_result)) evtest_rc brief_bench_end(uint16_t kind, uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc brief_bench_output(uint64_t run_id, const void *bytes, size_t len);
__attribute__((warn_unused_result)) evtest_rc brief_bench_stored(uint64_t run_id, uint8_t outcome, uint32_t bytes);
__attribute__((warn_unused_result)) evtest_rc brief_bench_failed(uint64_t run_id, uint8_t step, uint8_t reason);
__attribute__((warn_unused_result)) evtest_rc brief_bench_restart(void);
__attribute__((warn_unused_result)) evtest_rc brief_bench_stop(uint64_t run_id);
void brief_bench_lose_notes(void);
__attribute__((warn_unused_result)) const run_brief_table *brief_bench_table(void);
__attribute__((warn_unused_result)) const run_brief_slot *brief_bench_slot(uint64_t run_id);
__attribute__((warn_unused_result)) uint32_t brief_bench_kinds(uint16_t kind);
__attribute__((warn_unused_result)) uint32_t brief_bench_holding(const char *word, uint16_t *kind);
__attribute__((warn_unused_result)) bool brief_bench_has(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool brief_bench_wanted(const void *tail, uint32_t len, run_wanted *fixed);
__attribute__((warn_unused_result)) bool brief_bench_part(const void *text, uint32_t len);

#endif
