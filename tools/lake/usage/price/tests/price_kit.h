#ifndef TOOLS_LAKE_USAGE_PRICE_TESTS_PRICE_KIT_H
#define TOOLS_LAKE_USAGE_PRICE_TESTS_PRICE_KIT_H

#include <stdint.h>

#include "tools/lake/usage/price/usage_price.h"

typedef struct price_case {
    const char *model;
    int64_t time_ms;
    uint64_t tokens[USAGE_KINDS];
} price_case;

const usage_answer *price_kit_answer(const price_case *given);

#endif
