#ifndef SYSTEMS_MONEY_MONEY_SALES_TESTS_SALES_FUZZ_MODEL_H
#define SYSTEMS_MONEY_MONEY_SALES_TESTS_SALES_FUZZ_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/sales/tests/sales_bench.h"
#include "systems/money/money/sales/tests/sales_direct.h"

void sales_fmodel_put(const money_sales_shared_sales *part, const money_sales_receipt *receipt, direct_sink *predicted,
                money_sales_shared_sales *after);
void fmodel_mark(const money_sales_shared_sales *part, int64_t up_to_utc, direct_sink *predicted,
                 money_sales_shared_sales *after);
typedef struct fmodel_income_step {
    const money_sales_shared_sales *part;
    const money_sales_night_income *income;
    int64_t time_us;
} fmodel_income_step;

void fmodel_income(const fmodel_income_step *step, direct_sink *predicted, money_sales_shared_sales *after);
__attribute__((warn_unused_result)) bool fmodel_same_outputs(const direct_sink *predicted, const direct_sink *actual);

#endif
