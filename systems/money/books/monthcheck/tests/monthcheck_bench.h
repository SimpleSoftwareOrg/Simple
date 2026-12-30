#ifndef SYSTEMS_MONEY_BOOKS_MONTHCHECK_TESTS_MONTHCHECK_BENCH_H
#define SYSTEMS_MONEY_BOOKS_MONTHCHECK_TESTS_MONTHCHECK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/books/monthcheck/src/monthcheck_glue.h"
#include "systems/money/books/monthcheck/tests/monthcheck_world.h"
#include "systems/money/foreign/money_foreign.h"

enum { BENCH_SYSTEM = 2, BENCH_OTHER_SYSTEM = 5, BENCH_NEVER_SEQ = 999999 };

__attribute__((warn_unused_result)) bool monthcheck_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *monthcheck_bench_kit(void);
void monthcheck_bench_refusing(bool value);
__attribute__((warn_unused_result)) const bankbook_book *monthcheck_bench_bank(void);
__attribute__((warn_unused_result)) const monthend_months *monthcheck_bench_months(void);
__attribute__((warn_unused_result)) const monthcheck_raises *monthcheck_bench_raises(void);
__attribute__((warn_unused_result)) evtest_rc bench_preset_world(void);
__attribute__((warn_unused_result)) evtest_rc monthcheck_bench_preset(const char *selector, const void *bytes, uint32_t length);

__attribute__((warn_unused_result)) int64_t monthcheck_bench_at(const char *day);
__attribute__((warn_unused_result)) evtest_rc monthcheck_bench_tick(int64_t now_s);
__attribute__((warn_unused_result)) evtest_rc monthcheck_bench_step(const evtest_event *event);
__attribute__((warn_unused_result)) uint16_t monthcheck_bench_lift_count(void);
__attribute__((warn_unused_result)) evtest_rc monthcheck_bench_lift(uint16_t index, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc monthcheck_bench_start(int64_t time_us);
__attribute__((warn_unused_result)) monthcheck_world monthcheck_bench_world(void);
__attribute__((warn_unused_result)) clockwake_need monthcheck_bench_need(int64_t time_us);
__attribute__((warn_unused_result)) uint16_t monthcheck_bench_bound_kind(uint16_t bind);
__attribute__((warn_unused_result)) evtest_rc monthcheck_bench_fold(uint16_t kind, const void *payload, uint32_t length);
__attribute__((warn_unused_result)) evtest_rc monthcheck_bench_refusal(uint64_t origin_seq, uint16_t origin_system);
__attribute__((warn_unused_result)) evtest_rc monthcheck_bench_opened(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
__attribute__((warn_unused_result)) evtest_rc monthcheck_bench_rejected(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
__attribute__((warn_unused_result)) evtest_rc monthcheck_bench_fold_raise(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);

__attribute__((warn_unused_result)) uint32_t monthcheck_bench_outputs(void);
__attribute__((warn_unused_result)) uint32_t monthcheck_bench_count(uint16_t kind);
__attribute__((warn_unused_result)) bool monthcheck_bench_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) uint64_t monthcheck_bench_seq_of(uint16_t kind);
__attribute__((warn_unused_result)) bool monthcheck_bench_raised(notify_raise *raise);
__attribute__((warn_unused_result)) bool monthcheck_bench_raised_about(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
void bench_month_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], const char *month, uint8_t closes);
void bench_numbered_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], uint8_t number, const char *month);

#endif
