#ifndef TOOLS_LAKE_USAGE_PRICE_USAGE_PRICE_H
#define TOOLS_LAKE_USAGE_PRICE_USAGE_PRICE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "tools/lake/usage/record/usage_record.h"

enum { USAGE_PRICE_ROWS = 256, USAGE_PRICE_SOURCE_BYTES = 128 };

typedef enum {
    USAGE_PRICE_FRESH = 0,
    USAGE_PRICE_CACHE_READ,
    USAGE_PRICE_WRITE_5M,
    USAGE_PRICE_WRITE_1H,
    USAGE_PRICE_OUT,
    USAGE_PRICE_COLUMNS
} usage_price_column;

typedef struct usage_price_row {
    char model[USAGE_TEXT_BYTES + 1];
    uint8_t known;
    int32_t from_day;
    uint64_t above_prompt;
    uint64_t prices[USAGE_PRICE_COLUMNS];
} usage_price_row;

typedef struct usage_prices {
    uint32_t count;
    uint32_t line;
    usage_price_row rows[USAGE_PRICE_ROWS];
} usage_prices;

typedef enum { USAGE_PRICES_OK = 0, USAGE_PRICES_MALFORMED, USAGE_PRICES_REPEATED, USAGE_PRICES_FULL } usage_prices_rc;

typedef struct usage_cost {
    uint64_t millionths;
    uint64_t unpriced_tokens;
    bool partial;
} usage_cost;

usage_prices_rc usage_prices_read(usage_prices *prices, core_str_t text);
bool usage_price_of(const usage_prices *prices, const usage_answer *answer, usage_cost *cost);

#endif
