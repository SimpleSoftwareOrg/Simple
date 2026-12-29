#ifndef SYSTEMS_DEMO_TALLY_COUNTS_COUNTER_TESTS_COUNTER_BENCH_H
#define SYSTEMS_DEMO_TALLY_COUNTS_COUNTER_TESTS_COUNTER_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counter/counter.h"

__attribute__((warn_unused_result)) bool counter_bench_open(void);
__attribute__((warn_unused_result)) evtest *counter_bench_get(void);
__attribute__((warn_unused_result)) const counter_totals *counter_bench_totals(void);
__attribute__((warn_unused_result)) evtest_rc counter_bench_deliver(uint16_t kind, const void *bytes, uint32_t length, bool stored);
__attribute__((warn_unused_result)) evtest_rc counter_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);
__attribute__((warn_unused_result)) evtest_rc counter_bench_add(uint32_t counter, int32_t amount, bool stored);
__attribute__((warn_unused_result)) evtest_rc counter_bench_added(uint32_t counter, int64_t total, bool stored);

__attribute__((warn_unused_result)) call_request counter_bench_call(void);
__attribute__((warn_unused_result)) evtest_rc counter_bench_ask_add(uint32_t counter, int32_t amount, bool stored);
__attribute__((warn_unused_result)) evtest_rc counter_bench_ask_show(uint32_t counter, bool stored);
__attribute__((warn_unused_result)) evtest_rc counter_bench_answered(const counts_answered *answered, bool stored);
__attribute__((warn_unused_result)) evtest_rc counter_bench_fold_outputs(void);
__attribute__((warn_unused_result)) bool counter_bench_only_answered(const counts_answered *expected);
__attribute__((warn_unused_result)) bool counter_bench_only_answered_of(const counts_answered *expected);

#endif
