#ifndef SYSTEMS_FACTORY_WORK_RUN_RUN_OUTPUT_TESTS_OUTPUT_BENCH_H
#define SYSTEMS_FACTORY_WORK_RUN_RUN_OUTPUT_TESTS_OUTPUT_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_keep/run_keep.h"
#include "systems/factory_work/run/run_output/run_output.h"

enum { OUTPUT_BENCH_BLOBS = 16 };

__attribute__((warn_unused_result)) bool output_bench_open(void);
__attribute__((warn_unused_result)) uint32_t output_bench_put(const char *bytes, uint32_t len);
void output_bench_lose(uint32_t blob);
void output_bench_hash(uint32_t blob, uint8_t *hash);
__attribute__((warn_unused_result)) evtest_rc output_bench_stored(uint64_t run_id, uint8_t stream, uint32_t index, uint32_t blob);
__attribute__((warn_unused_result)) evtest_rc output_bench_want_run(uint64_t run_id);
__attribute__((warn_unused_result)) evtest_rc output_bench_ask(const run_output_wanted *wanted);
__attribute__((warn_unused_result)) uint32_t output_bench_count(void);
__attribute__((warn_unused_result)) bool output_bench_is(uint32_t index, uint16_t kind, const void *payload, uint32_t len);
__attribute__((warn_unused_result)) bool output_bench_window(run_output_window *window, const char **text);
__attribute__((warn_unused_result)) const run_output_index *output_bench_index(void);
__attribute__((warn_unused_result)) const run_output_stream *output_bench_stream(uint64_t run_id, uint8_t stream);

#endif
