#ifndef SYSTEMS_MONEY_BOOKS_MONTHCHANGE_TESTS_MONTHCHANGE_BENCH_H
#define SYSTEMS_MONEY_BOOKS_MONTHCHANGE_TESTS_MONTHCHANGE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/books/monthchange/src/monthchange_inner.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"
#include "systems/money/foreign/money_foreign.h"

enum { BENCH_SYSTEM = 2, BENCH_OTHER_SYSTEM = 5, BENCH_NEVER_SEQ = 999999 };

__attribute__((warn_unused_result)) bool monthchange_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *monthchange_bench_kit(void);
void monthchange_bench_refusing(bool value);
void monthchange_bench_window(bool closed);
__attribute__((warn_unused_result)) const monthchange_raises *monthchange_bench_raises(void);
__attribute__((warn_unused_result)) evtest_rc monthchange_bench_preset_world(void);
__attribute__((warn_unused_result)) monthchange_world monthchange_bench_world(void);
__attribute__((warn_unused_result)) clockwake_need monthchange_bench_need(int64_t time_us);
__attribute__((warn_unused_result)) uint16_t monthchange_bench_bound_kind(uint16_t bind);

__attribute__((warn_unused_result)) int64_t monthchange_bench_at(const char *day);
__attribute__((warn_unused_result)) evtest_rc monthchange_bench_tick(int64_t now_s);
__attribute__((warn_unused_result)) evtest_rc monthchange_bench_step(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc monthchange_bench_link(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc monthchange_bench_start(int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc monthchange_bench_fold(uint16_t kind, const void *payload, uint32_t length);
__attribute__((warn_unused_result)) evtest_rc monthchange_bench_refusal(uint64_t origin_seq, uint16_t origin_system);
__attribute__((warn_unused_result)) evtest_rc monthchange_bench_opened(const uint8_t subject[BOOKS_SUBJECT_BYTES]);
__attribute__((warn_unused_result)) evtest_rc monthchange_bench_rejected(const uint8_t subject[BOOKS_SUBJECT_BYTES]);
__attribute__((warn_unused_result)) evtest_rc monthchange_bench_fold_raise(const uint8_t subject[BOOKS_SUBJECT_BYTES]);

__attribute__((warn_unused_result)) uint32_t monthchange_bench_outputs(void);
__attribute__((warn_unused_result)) uint32_t monthchange_bench_count(uint16_t kind);
__attribute__((warn_unused_result)) bool monthchange_bench_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) bool monthchange_bench_raised(notify_raise *raise, char title[NOTIFY_TITLE_MAX + 1]);
void monthchange_bench_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], const char *month, uint8_t closes);

#endif
