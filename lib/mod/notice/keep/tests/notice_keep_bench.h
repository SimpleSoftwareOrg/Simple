#ifndef LIB_MOD_NOTICE_KEEP_TESTS_NOTICE_KEEP_BENCH_H
#define LIB_MOD_NOTICE_KEEP_TESTS_NOTICE_KEEP_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/notice/keep/notice_keep.h"
#include "lib/mod/notice/keep/tests/notice_keep_sender.h"
#include "lib/rt/evtest/evtest.h"

enum {
    KEEP_BENCH_RAISE = 4096,
    KEEP_BENCH_OVER,
    KEEP_BENCH_KEPT,
    KEEP_BENCH_CLOSED,
    KEEP_BENCH_REFUSED,
    KEEP_BENCH_ANSWERED,
    KEEP_BENCH_HANDED,
    KEEP_BENCH_LATER,
    KEEP_BENCH_MANY
};

enum { KEEP_BENCH_REVIEW = 1, KEEP_BENCH_MACHINE, KEEP_BENCH_ACT, KEEP_BENCH_NEWS, KEEP_BENCH_FULL, KEEP_BENCH_BROKEN, KEEP_BENCH_STRANGE };

enum { KEEP_BENCH_T0 = 1900000000, KEEP_BENCH_HOUR = 3600, KEEP_BENCH_DAY = 86400 };

__attribute__((warn_unused_result)) bool keep_bench_open(bool replay_each);
__attribute__((warn_unused_result)) evtest_kit *keep_bench_kit(void);
__attribute__((warn_unused_result)) const keep_state *keep_bench_state(void);
void keep_bench_change_table(void);
__attribute__((warn_unused_result)) bool keep_bench_replays(void);
__attribute__((warn_unused_result)) bool keep_bench_restart(uint32_t at_s);
__attribute__((warn_unused_result)) evtest_rc keep_bench_step(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);
__attribute__((warn_unused_result)) int64_t keep_bench_us(uint32_t at_s);

__attribute__((warn_unused_result)) notice_keep_say keep_bench_says(uint16_t kind, uint32_t thing, uint64_t source);
__attribute__((warn_unused_result)) notice_keep_say keep_bench_ends(uint16_t kind, uint32_t thing, uint64_t source);
__attribute__((warn_unused_result)) bool keep_bench_send(const notice_keep_say *say, uint32_t at_s);
__attribute__((warn_unused_result)) bool keep_bench_send_broken(const notice_keep_say *say, uint32_t at_s);
__attribute__((warn_unused_result)) bool keep_bench_answered(uint64_t number, uint32_t at_s);
void keep_bench_from(uint64_t source_number);
__attribute__((warn_unused_result)) uint64_t keep_bench_next(void);
__attribute__((warn_unused_result)) bool keep_bench_raise(uint16_t kind, uint32_t thing, uint64_t source, uint32_t at_s);
__attribute__((warn_unused_result)) bool keep_bench_over(uint16_t kind, uint32_t thing, uint64_t source, uint32_t at_s);
__attribute__((warn_unused_result)) bool keep_bench_many(uint32_t count, uint32_t at_s);

__attribute__((warn_unused_result)) uint32_t keep_bench_count(uint16_t kind);
__attribute__((warn_unused_result)) bool keep_bench_silent(void);
__attribute__((warn_unused_result)) bool keep_bench_heard(uint16_t kind, uint32_t nth, void *event, uint32_t length);
__attribute__((warn_unused_result)) uint32_t keep_bench_refused(void);
__attribute__((warn_unused_result)) uint32_t keep_bench_open_rows(void);
__attribute__((warn_unused_result)) uint32_t keep_bench_rows(void);
__attribute__((warn_unused_result)) const notice_row *keep_bench_row(uint16_t kind, uint32_t thing);
__attribute__((warn_unused_result)) bool keep_bench_is_open(uint16_t kind, uint32_t thing);

#endif
