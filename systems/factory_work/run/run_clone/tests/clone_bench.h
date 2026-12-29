#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_CLONE_TESTS_CLONE_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_CLONE_TESTS_CLONE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_clone/run_clone.h"
#include "systems/factory_work/run/run_container/run_container.h"
#include "systems/factory_work/run/run_keep/run_keep.h"

enum { CLONE_BENCH_BLOBS = 32, CLONE_BENCH_TASK = 3, CLONE_BENCH_WALL = 60000 };

__attribute__((warn_unused_result)) bool clone_bench_open(void);
__attribute__((warn_unused_result)) const evtest *clone_bench_view(void);
__attribute__((warn_unused_result)) evtest_rc clone_bench_want(uint64_t run_id, const char *base);
__attribute__((warn_unused_result)) evtest_rc clone_bench_follows(uint64_t run_id, uint32_t patch_bytes, const uint8_t *patch);
__attribute__((warn_unused_result)) evtest_rc clone_bench_check(uint64_t run_id, uint32_t patch_bytes, const uint8_t *patch);
__attribute__((warn_unused_result)) evtest_rc clone_bench_exit(uint64_t run_id, int32_t code);
__attribute__((warn_unused_result)) evtest_rc clone_bench_end(uint16_t kind, uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc clone_bench_output(uint64_t run_id, const char *text);
__attribute__((warn_unused_result)) evtest_rc clone_bench_output_hash(uint64_t run_id, uint8_t stream, uint32_t index, const uint8_t *hash);
__attribute__((warn_unused_result)) evtest_rc clone_bench_blob(const uint8_t *hash, const void *bytes, uint32_t len);
__attribute__((warn_unused_result)) evtest_rc clone_bench_stop(uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc clone_bench_brief_failed(uint64_t run_id, uint8_t reason);
__attribute__((warn_unused_result)) evtest_rc clone_bench_restart(void);
void clone_bench_clear_follow(uint64_t run_id);
__attribute__((warn_unused_result)) const run_clone_table *clone_bench_table(void);
__attribute__((warn_unused_result)) const run_clone_slot *clone_bench_slot(uint64_t run_id);
__attribute__((warn_unused_result)) uint32_t clone_bench_kinds(uint16_t kind);
__attribute__((warn_unused_result)) bool clone_bench_has(uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool clone_bench_wanted(const void *tail, uint32_t len, run_wanted *fixed);

#endif
