#ifndef SYSTEMS_MONEY_BOOKS_RULES_TESTS_RULES_BENCH_H
#define SYSTEMS_MONEY_BOOKS_RULES_TESTS_RULES_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/books/rules/tests/rules_world.h"

enum { BENCH_SYSTEM = 2, BENCH_SLOT = 5, BENCH_TOOL = 7, BENCH_NO_KIND = 0xFFFF };

static const int64_t BENCH_TIME_US = 1796400000000000;

__attribute__((warn_unused_result)) bool rules_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *rules_bench_kit(void);
__attribute__((warn_unused_result)) books_suggest rules_bench_request(const rules_range *range, uint32_t offset);
__attribute__((warn_unused_result)) evtest_rc bench_suggest(const books_suggest *request);
__attribute__((warn_unused_result)) uint32_t rules_bench_outputs(void);
__attribute__((warn_unused_result)) uint16_t rules_bench_kind(uint32_t index);
__attribute__((warn_unused_result)) books_answered rules_bench_answer(void);
__attribute__((warn_unused_result)) bool rules_bench_direct(const books_suggest *request, uint32_t read_count, books_answered *answered);

#endif
