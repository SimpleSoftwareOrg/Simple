#ifndef LIB_MOD_ENDPOINTS_TESTS_ENDPOINTS_BENCH_H
#define LIB_MOD_ENDPOINTS_TESTS_ENDPOINTS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/declare/catalog/declare_catalog.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/mod/endpoints/endpoints.h"
#include "lib/rt/evtest/evtest.h"

enum { BENCH_ROW_KIND = 4096, BENCH_VERDICT_KIND = 4097, BENCH_FRONT_SYSTEM = 3, BENCH_FRONT_SLOT = 1 };

typedef enum { BENCH_DELIVER = 1, BENCH_FOLD, BENCH_STEP } bench_how;

typedef struct bench_record {
    declare_row row;
    unsigned char wire[DECLARE_WIRE_MAX];
} bench_record;

__attribute__((warn_unused_result)) bool endpoints_bench_open(call_address own, uint16_t system_number);
__attribute__((warn_unused_result)) bool endpoints_bench_open_front(void);
__attribute__((warn_unused_result)) evtest_kit *endpoints_bench_kit(void);
__attribute__((warn_unused_result)) const endpoints_state *endpoints_bench_state(void);
__attribute__((warn_unused_result)) evtest_rc endpoints_bench_take(bench_how how, const bench_record *record, uint32_t tail_bytes, bool stored);
__attribute__((warn_unused_result)) evtest_rc endpoints_bench_send(bench_how how, const bench_record *record);
__attribute__((warn_unused_result)) uint32_t endpoints_bench_outputs(void);
__attribute__((warn_unused_result)) bool endpoints_bench_verdict(uint32_t index, endpoints_verdict *verdict);
__attribute__((warn_unused_result)) bool endpoints_bench_answers(const bench_record *record, uint8_t verdict, uint32_t generation);
__attribute__((warn_unused_result)) bool endpoints_bench_decides(const bench_record *record, uint8_t verdict, uint32_t generation);
__attribute__((warn_unused_result)) call_address endpoints_bench_front(void);
__attribute__((warn_unused_result)) const char *endpoints_bench_digest(const endpoints_state *state);
__attribute__((warn_unused_result)) bool endpoints_bench_texts_sound(const endpoints_state *state);

#endif
