#ifndef LIB_MOD_DECLARE_TESTS_DECLARE_BENCH_H
#define LIB_MOD_DECLARE_TESTS_DECLARE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/declare/declare.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/rt/evtest/evtest.h"

enum { BENCH_TICK = 4096, BENCH_ROW = 4097, BENCH_VERDICT = 4098, BENCH_WAKE = 4099 };

enum { BENCH_SECOND = 1000000, BENCH_SYSTEM = 2, BENCH_SLOT = 1, BENCH_MANY_TOOLS = 20, BENCH_NAME_BYTES = 16 };

enum { BENCH_ROUTED_TAIL = 16 };

enum { BENCH_HUGE_TOOLS = 328, BENCH_HUGE_FAMILIES = 40, BENCH_HUGE_ACTIONS = 328, BENCH_HUGE_ENDPOINTS = 12 };

enum { BENCH_CROWD_ACTIONS = 246, BENCH_CROWD_FAMILIES = 23, BENCH_CROWD_ROWS = 2 + BENCH_CROWD_FAMILIES + BENCH_CROWD_ACTIONS + 2 };

enum { BENCH_FAT_TOOLS = 12, BENCH_FAT_DESCRIPTION = 8000, BENCH_FAT_SCHEMA = 16000 };

typedef enum { BENCH_SMALL = 1, BENCH_MANY, BENCH_FRONT, BENCH_BAD, BENCH_HUGE, BENCH_WIDE, BENCH_CROWD, BENCH_FAT } bench_set;

typedef struct bench_wire {
    unsigned char bytes_of[DECLARE_WIRE_MAX];
    unsigned char hash[DECLARE_HASH_BYTES];
    uint32_t bytes;
    uint32_t reserved;
} bench_wire;

extern const int64_t declare_bench_t0;

__attribute__((warn_unused_result)) call_address bench_own(void);
__attribute__((warn_unused_result)) const declare_table *declare_bench_table(bench_set set);
void declare_bench_reword(uint32_t actions);
__attribute__((warn_unused_result)) bool declare_bench_open(bench_set set, call_address own);
__attribute__((warn_unused_result)) evtest_kit *declare_bench_kit(void);
__attribute__((warn_unused_result)) const declare_progress *bench_progress(void);
__attribute__((warn_unused_result)) const declare_wait *bench_wait(uint8_t row_kind, uint16_t row);
void mod_declare_bench_refuse(bool refusing);
__attribute__((warn_unused_result)) int64_t bench_time(void);

__attribute__((warn_unused_result)) evtest_rc declare_bench_start(uint64_t starts);
__attribute__((warn_unused_result)) evtest_rc declare_bench_tick(uint32_t missed, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc declare_bench_ticks(uint32_t count);
__attribute__((warn_unused_result)) evtest_rc declare_bench_fold(uint16_t kind, const void *payload, uint32_t length);
__attribute__((warn_unused_result)) evtest_rc declare_bench_fold_stored(uint16_t kind, const void *payload, uint32_t length);
__attribute__((warn_unused_result)) evtest_rc declare_bench_refused(uint64_t origin_seq, uint8_t reason);
__attribute__((warn_unused_result)) evtest_rc declare_bench_refused_handled(uint64_t origin_seq, uint8_t reason);
__attribute__((warn_unused_result)) uint32_t declare_bench_need(void);
__attribute__((warn_unused_result)) evtest_rc bench_verdict(uint8_t row_kind, uint16_t row, uint8_t verdict);
__attribute__((warn_unused_result)) evtest_rc bench_verdict_for(const declare_row *row, uint8_t verdict);
__attribute__((warn_unused_result)) evtest_rc bench_routed_row(const declare_row *row);

__attribute__((warn_unused_result)) uint32_t mod_declare_bench_sent(void);
__attribute__((warn_unused_result)) bool bench_sent_row(uint32_t nth, declare_row *row, uint64_t *seq);
__attribute__((warn_unused_result)) bool bench_sent_wire(uint32_t nth, const unsigned char **wire, uint32_t *bytes);
__attribute__((warn_unused_result)) bool bench_row_is(uint32_t nth, uint8_t row_kind, uint16_t row);
__attribute__((warn_unused_result)) uint32_t declare_bench_outputs(void);
__attribute__((warn_unused_result)) bool bench_same_progress(const declare_progress *before);
__attribute__((warn_unused_result)) uint32_t bench_waiting(void);
__attribute__((warn_unused_result)) uint32_t bench_written(void);

__attribute__((warn_unused_result)) bench_set bench_current(void);
__attribute__((warn_unused_result)) bool bench_begin(bench_set set);
__attribute__((warn_unused_result)) bool bench_silent(uint32_t count);
__attribute__((warn_unused_result)) bool bench_expected(uint8_t row_kind, uint16_t row, bench_wire *wire);
__attribute__((warn_unused_result)) bool bench_row_matches(uint32_t nth, uint8_t row_kind, uint16_t row);

#endif
