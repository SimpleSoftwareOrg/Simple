#ifndef SYSTEMS_MONEY_MONEY_SALES_TESTS_SALES_BENCH_H
#define SYSTEMS_MONEY_MONEY_SALES_TESTS_SALES_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/money/sales/sales.h"

enum { BENCH_SYSTEM = 2, BENCH_NIGHT = 20792, BENCH_NEXT_NIGHT = 20793, BENCH_TIME_S = 1796000000 };

typedef struct bench_given {
    uint32_t receipt;
    int32_t night;
    uint8_t status;
    uint8_t kind;
    uint8_t reg;
} bench_given;

typedef struct bench_cents {
    int32_t cash;
    int32_t card;
    int32_t other;
    int32_t tip;
} bench_cents;

__attribute__((warn_unused_result)) bool sales_bench_open(void);
__attribute__((warn_unused_result)) evtest_kit *sales_bench_kit(void);
__attribute__((warn_unused_result)) const money_sales_shared_sales *bench_part(void);
__attribute__((warn_unused_result)) bool sales_bench_preset(const money_sales_shared_sales *part);
void sales_bench_keep(money_sales_shared_sales *part, uint32_t slot, const money_sales_shared_kept *kept);
void sales_bench_refusing(bool value);

__attribute__((warn_unused_result)) evtest_rc sales_bench_put(const money_sales_receipt *receipt);
__attribute__((warn_unused_result)) evtest_rc sales_bench_put_at(const money_sales_receipt *receipt, int64_t time_us);
__attribute__((warn_unused_result)) money_sales_night_income bench_income(int32_t night, int64_t bar, int64_t door, uint32_t visitors);
__attribute__((warn_unused_result)) evtest_rc bench_put_income(const money_sales_night_income *income);
__attribute__((warn_unused_result)) evtest_rc bench_put_income_at(const money_sales_night_income *income, int64_t time_us);
__attribute__((warn_unused_result)) evtest_rc sales_bench_mark(int64_t up_to_utc);
__attribute__((warn_unused_result)) evtest_rc bench_store_receipt(const money_sales_receipt *receipt);
__attribute__((warn_unused_result)) evtest_rc bench_store_totals(int32_t night, int64_t bar, int64_t door);
__attribute__((warn_unused_result)) evtest_rc bench_store_visitors(int32_t night, uint32_t visitors);
__attribute__((warn_unused_result)) evtest_rc bench_store_mark(int64_t up_to_utc);
__attribute__((warn_unused_result)) bool bench_fill_nights(int32_t first, uint32_t count);

__attribute__((warn_unused_result)) uint32_t sales_bench_count(void);
__attribute__((warn_unused_result)) uint16_t sales_bench_kind(uint32_t index);
__attribute__((warn_unused_result)) bool sales_bench_output(uint32_t index, void *bytes, uint32_t length);
__attribute__((warn_unused_result)) money_sales_rejected bench_rejected_at(uint32_t index);
__attribute__((warn_unused_result)) bool bench_refused_with(uint8_t reason);
__attribute__((warn_unused_result)) money_answered_income bench_income_answer_at(uint32_t index);
__attribute__((warn_unused_result)) bool bench_figures_at(uint32_t index, sales_figures *figures);
__attribute__((warn_unused_result)) bool bench_figures_follow(uint32_t index, int32_t night);
__attribute__((warn_unused_result)) uint32_t sales_bench_count_of(uint16_t kind);

__attribute__((warn_unused_result)) int64_t sales_bench_start(int32_t night);
__attribute__((warn_unused_result)) money_sales_receipt sales_bench_receipt(const bench_given *given);
__attribute__((warn_unused_result)) money_sales_receipt bench_sale(uint32_t receipt, int32_t night);
__attribute__((warn_unused_result)) money_sales_receipt bench_in_state(uint32_t receipt, uint8_t status);
void sales_bench_amounts(money_sales_receipt *receipt, const bench_cents *cents);
__attribute__((warn_unused_result)) money_sales_night_totals sales_bench_totals_of(int32_t night, int64_t bar, int64_t door);
__attribute__((warn_unused_result)) bool bench_income_balances(const money_sales_shared_night *night);

#endif
