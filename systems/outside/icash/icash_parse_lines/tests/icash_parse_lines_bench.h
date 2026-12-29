#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_LINES_TESTS_ICASH_PARSE_LINES_BENCH_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_LINES_TESTS_ICASH_PARSE_LINES_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/icash/icash_parse_lines/icash_parse_lines.h"
#include "systems/outside/icash/icash_parse_receipts/icash_parse_receipts.h"
#include "systems/trade/mix/catalog/mix_catalog.h"

enum { LINES_BENCH_NOW = 1767992472, LINES_BENCH_NIGHT = 20462, LINES_BENCH_RECEIPT = 5001 };

typedef struct lines_bench_out {
    mix_put_receipt_lines head;
    mix_receipt_line lines[MIX_LINES_MAX];
    uint32_t length;
} lines_bench_out;

__attribute__((warn_unused_result)) bool lines_bench_reset(void);
void lines_bench_tills(const icash_parse_receipts_tills *tills);
__attribute__((warn_unused_result)) const icash_parse_lines_gos *lines_bench_gos(void);
__attribute__((warn_unused_result)) uint64_t lines_bench_go(uint16_t service, uint16_t operation, uint32_t receipt);
__attribute__((warn_unused_result)) outcall_answered lines_bench_answered(uint64_t go_seq);
__attribute__((warn_unused_result)) evtest_rc lines_bench_answer(const outcall_answered *answered, bool in_blob);
__attribute__((warn_unused_result)) uint32_t lines_bench_outputs(void);
__attribute__((warn_unused_result)) bool lines_bench_output(uint32_t index, lines_bench_out *into);

#endif
