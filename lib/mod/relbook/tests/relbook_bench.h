#ifndef LIB_MOD_RELBOOK_TESTS_RELBOOK_BENCH_H
#define LIB_MOD_RELBOOK_TESTS_RELBOOK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/relbook/relbook.h"
#include "lib/rt/evtest/evtest.h"

enum {
    RELBOOK_BENCH_ORDERED = EV_SCOPE_KINDS,
    RELBOOK_BENCH_PERSON_FOUND,
    RELBOOK_BENCH_COPY_READY,
    RELBOOK_BENCH_MOVED,
    RELBOOK_BENCH_YES_WANTED,
    RELBOOK_BENCH_AGREED,
    RELBOOK_BENCH_STOP_ASKED,
    RELBOOK_BENCH_DIFFERED,
    RELBOOK_BENCH_STOPPED,
    RELBOOK_BENCH_ENDED,
    RELBOOK_BENCH_FROZEN,
    RELBOOK_BENCH_FIGURES_WANTED,
    RELBOOK_BENCH_FIGURES,
    RELBOOK_BENCH_FOUND_LIVE,
    RELBOOK_BENCH_TICK,
    RELBOOK_BENCH_WAKE
};

extern const int64_t relbook_bench_t0;

__attribute__((warn_unused_result)) bool relbook_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *relbook_bench_kit(void);
__attribute__((warn_unused_result)) const relbook_book *relbook_bench_book(void);
__attribute__((warn_unused_result)) uint32_t relbook_bench_wake_s(void);
__attribute__((warn_unused_result)) int64_t relbook_bench_now(void);
void relbook_bench_pass(uint32_t seconds);
void relbook_bench_set_time(int64_t time_us);
__attribute__((warn_unused_result)) bool relbook_bench_step(uint16_t kind, const void *payload, uint32_t length);
__attribute__((warn_unused_result)) bool relbook_bench_fold(uint16_t kind, const void *payload, uint32_t length);
__attribute__((warn_unused_result)) bool relbook_bench_restart(void);
__attribute__((warn_unused_result)) bool relbook_bench_refolds(void);
__attribute__((warn_unused_result)) uint32_t relbook_bench_count(uint16_t kind);
__attribute__((warn_unused_result)) bool relbook_bench_last(uint16_t kind, void *event, uint32_t length);

#endif
