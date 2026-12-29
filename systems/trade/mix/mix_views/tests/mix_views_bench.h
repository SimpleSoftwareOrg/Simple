#ifndef SYSTEMS_TRADE_MIX_MIX_VIEWS_TESTS_MIX_VIEWS_BENCH_H
#define SYSTEMS_TRADE_MIX_MIX_VIEWS_TESTS_MIX_VIEWS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/trade/mix/mix_sales/tests/mix_sales_kit.h"
#include "systems/trade/mix/mix_views/mix_views.h"

typedef struct views_answer {
    bool replied;
    bool is_error;
    uint32_t outputs;
    const char *text;
} views_answer;

typedef struct views_receipt {
    uint32_t receipt;
    int32_t night;
    int32_t minutes_after_noon;
    uint8_t reg;
    uint8_t status;
    uint8_t count;
    const mix_kit_line *lines;
} views_receipt;

void views_sell(const views_receipt *receipt);
__attribute__((warn_unused_result)) views_answer views_ask_as(const mix_sales_book *book, uint8_t caller, uint16_t tool, const char *args);
__attribute__((warn_unused_result)) views_answer views_ask(const mix_sales_book *book, uint16_t tool, const char *args);

#endif
