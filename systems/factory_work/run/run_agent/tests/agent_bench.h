#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_AGENT_TESTS_AGENT_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_AGENT_TESTS_AGENT_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_agent/run_agent.h"

enum {
    AGENT_BENCH_BLOBS = 64,
    AGENT_BENCH_TASK = 3,
    AGENT_BENCH_WALL = 60000,
    AGENT_BENCH_SIGNAL = 9,
    AGENT_BENCH_TERM = 15,
    AGENT_BENCH_LOG = 256,
    AGENT_BENCH_RECORD = 128
};

__attribute__((warn_unused_result)) bool agent_bench_open(void);
__attribute__((warn_unused_result)) const evtest *agent_bench_view(void);
__attribute__((warn_unused_result)) evtest_rc agent_bench_want(uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc agent_bench_chunk(uint64_t run_id, uint32_t index, const char *bytes, uint32_t len);
__attribute__((warn_unused_result)) evtest_rc agent_bench_stderr(uint64_t run_id, uint32_t index, const char *bytes);
__attribute__((warn_unused_result)) evtest_rc agent_bench_lost_chunk(uint64_t run_id, uint32_t index);
__attribute__((warn_unused_result)) evtest_rc agent_bench_exit(uint64_t run_id, int32_t code, uint8_t term_kind, uint32_t chunks);
__attribute__((warn_unused_result)) evtest_rc agent_bench_end(uint16_t kind, uint64_t run_id, uint8_t reason);
__attribute__((warn_unused_result)) const run_agent_table *agent_bench_table(void);
__attribute__((warn_unused_result)) const run_agent_slot *agent_bench_slot(uint64_t run_id);
__attribute__((warn_unused_result)) uint32_t agent_bench_count(void);
__attribute__((warn_unused_result)) uint32_t agent_bench_kinds(uint16_t kind);
__attribute__((warn_unused_result)) bool agent_bench_output(uint16_t kind, uint32_t nth, void *event, uint32_t len);
__attribute__((warn_unused_result)) bool agent_bench_find(uint16_t kind, uint64_t run_id, void *event, uint32_t len);

#endif
