#ifndef LIB_MOD_ADVICEBOOK_TESTS_ADVICEBOOK_BENCH_H
#define LIB_MOD_ADVICEBOOK_TESTS_ADVICEBOOK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/advicebook/advicebook.h"
#include "lib/rt/evtest/evtest.h"

enum { ADVICEBOOK_BENCH_FOUND = 4096, ADVICEBOOK_BENCH_MADE = 4097, ADVICEBOOK_BENCH_ANSWERED = 4098, ADVICEBOOK_BENCH_GONE = 4099 };

enum { ADVICEBOOK_BENCH_PERSON = 7, ADVICEBOOK_BENCH_PROJECT = 0x01020304 };

typedef struct advicebook_bench_advice {
    advicebook_figures figures;
    const char *screen;
    const char *element;
    const char *sentence;
} advicebook_bench_advice;

extern const int64_t advicebook_bench_t0;
extern const int64_t advicebook_bench_day_us;

__attribute__((warn_unused_result)) bool advicebook_bench_open(void);
__attribute__((warn_unused_result)) bool advicebook_bench_restart(int64_t time_us);
__attribute__((warn_unused_result)) evtest_kit *advicebook_bench_kit(void);
__attribute__((warn_unused_result)) const advicebook_book *advicebook_bench_book(void);

__attribute__((warn_unused_result)) advicebook_bench_advice advicebook_bench_usual(const char *screen, const char *element);
__attribute__((warn_unused_result)) advicebook_bench_advice advicebook_bench_numbered(uint32_t index);
__attribute__((warn_unused_result)) advicebook_asking advicebook_bench_may_ask(const advicebook_bench_advice *advice, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc advicebook_bench_find(const advicebook_bench_advice *advice, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc advicebook_bench_fold_made(const advicebook_bench_advice *advice, uint64_t number);
__attribute__((warn_unused_result)) uint64_t advicebook_bench_made(void);
__attribute__((warn_unused_result)) uint64_t advicebook_bench_ask(const advicebook_bench_advice *advice, int64_t time_us);

__attribute__((warn_unused_result)) advicebook_answered advicebook_bench_word(uint64_t number, uint8_t answer);
__attribute__((warn_unused_result)) evtest_rc advicebook_bench_send_answer(const advicebook_answered *event, int64_t time_us);
__attribute__((warn_unused_result)) bool advicebook_bench_answer(uint64_t number, uint8_t answer, int64_t time_us);
__attribute__((warn_unused_result)) bool advicebook_bench_gone(uint64_t number, uint8_t why);
__attribute__((warn_unused_result)) uint32_t advicebook_bench_count(uint8_t state);

#endif
