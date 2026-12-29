#ifndef LIB_MOD_SWITCHES_TESTS_SWITCHES_BENCH_H
#define LIB_MOD_SWITCHES_TESTS_SWITCHES_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/switches/switches.h"
#include "lib/mod/switches/tests/switches_shop.h"
#include "lib/rt/evtest/evtest.h"

enum { SWITCHES_BENCH_PERSON = 4711, SWITCHES_BENCH_SETTER = 7, SWITCHES_BENCH_QUESTION = 55 };

extern const int64_t switches_bench_t0;
extern const switches_table switches_bench_table;

__attribute__((warn_unused_result)) switches_table switches_bench_many(uint32_t block, uint16_t count);

__attribute__((warn_unused_result)) bool switches_bench_open(const switches_table *table);
__attribute__((warn_unused_result)) bool switches_bench_restart(const switches_table *table, int64_t time_us);
__attribute__((warn_unused_result)) evtest_kit *switches_bench_kit(void);
__attribute__((warn_unused_result)) const switches_book *switches_bench_book(void);

__attribute__((warn_unused_result)) switches_set switches_bench_order(uint8_t state, uint64_t customer, uint32_t value);
__attribute__((warn_unused_result)) evtest_rc switches_bench_send(const switches_set *event, const char *name, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc switches_bench_set_with(const switches_set *event, const char *name, int64_t time_us);
__attribute__((warn_unused_result)) bool switches_bench_set(const char *name, uint8_t state, uint64_t customer, uint32_t value);
__attribute__((warn_unused_result)) bool switches_bench_on(const char *name, uint64_t customer);

__attribute__((warn_unused_result)) evtest_rc switches_bench_step(uint16_t kind, const void *payload, uint32_t length);
__attribute__((warn_unused_result)) uint64_t switches_bench_place_order(uint64_t customer);
__attribute__((warn_unused_result)) uint32_t switches_bench_priced(void);
__attribute__((warn_unused_result)) uint32_t switches_bench_pay(uint64_t order);

#endif
