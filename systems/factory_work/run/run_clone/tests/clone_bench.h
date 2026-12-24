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

bool clone_bench_open(void);
const evtest *clone_bench_view(void);
evtest_rc clone_bench_want(uint64_t run_id, const char *base);
evtest_rc clone_bench_follows(uint64_t run_id, uint32_t patch_bytes, const uint8_t *patch);
evtest_rc clone_bench_check(uint64_t run_id, uint32_t patch_bytes, const uint8_t *patch);
evtest_rc clone_bench_exit(uint64_t run_id, int32_t code);
evtest_rc clone_bench_end(uint16_t kind, uint64_t run_id);
evtest_rc clone_bench_output(uint64_t run_id, const char *text);
evtest_rc clone_bench_output_hash(uint64_t run_id, uint8_t stream, uint32_t index, const uint8_t *hash);
evtest_rc clone_bench_blob(const uint8_t *hash, const void *bytes, uint32_t len);
evtest_rc clone_bench_stop(uint64_t run_id);
evtest_rc clone_bench_brief_failed(uint64_t run_id, uint8_t reason);
evtest_rc clone_bench_restart(void);
void clone_bench_clear_follow(uint64_t run_id);
const run_clone_table *clone_bench_table(void);
const run_clone_slot *clone_bench_slot(uint64_t run_id);
uint32_t clone_bench_kinds(uint16_t kind);
bool clone_bench_has(uint16_t kind, const void *payload, uint32_t len);
bool clone_bench_wanted(const void *tail, uint32_t len, run_wanted *fixed);

#endif
