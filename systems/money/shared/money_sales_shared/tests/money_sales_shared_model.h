#ifndef SYSTEMS_MONEY_SHARED_MONEY_SALES_SHARED_TESTS_MONEY_SALES_SHARED_MODEL_H
#define SYSTEMS_MONEY_SHARED_MONEY_SALES_SHARED_TESTS_MONEY_SALES_SHARED_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/slotindex/tests/slotindex_kit.h"
#include "systems/money/shared/money_sales_shared/tests/money_sales_shared_bench.h"

enum { MODEL_FOREIGN_FIRST = 100000 };

void sales_shared_model_reset(void);
__attribute__((warn_unused_result)) uint32_t model_bucket(const void *rows, uint32_t slot);
void model_preset(uint8_t choice, uint32_t raw, money_sales_shared_sales *image);
void model_receipt(const money_sales_receipt *fact);
void model_totals_set(const money_sales_night_totals *fact);
void model_totals_dropped(const money_sales_night_totals *fact);
void model_visitors(const money_sales_night_visitors *fact);
void model_mark(const money_sales_mark *fact);
void sales_shared_model_rejected(const money_sales_rejected *fact);
void sales_shared_model_build(money_sales_shared_sales *expected);

#endif
