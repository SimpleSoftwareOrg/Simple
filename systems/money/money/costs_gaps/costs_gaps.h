#ifndef SYSTEMS_MONEY_MONEY_COSTS_GAPS_COSTS_GAPS_H
#define SYSTEMS_MONEY_MONEY_COSTS_GAPS_COSTS_GAPS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/money/money/costs_month/costs_month.h"

enum { COSTS_GAPS_MAX = 64, COSTS_GAP_LINES_MAX = 8, COSTS_GAP_KEY_BYTES = 16 };
enum { COSTS_GAP_CREW = 1, COSTS_GAP_LINE, COSTS_GAP_BILL };

typedef struct costs_gap {
    int64_t each_cents;
    uint64_t each_number;
    uint32_t nights;
    uint32_t line[COSTS_GAP_LINES_MAX];
    int32_t since_day;
    uint8_t kind, n_lines;
    bool suggested;
    uint8_t reserved;
    char key[COSTS_GAP_KEY_BYTES];
} costs_gap;

typedef struct costs_gaps {
    costs_gap gap[COSTS_GAPS_MAX];
    uint32_t count;
    uint32_t left_out;
} costs_gaps;

void costs_gaps_find(const costs_month_input *input, costs_month_scratch *scratch, costs_gaps *out);
__attribute__((warn_unused_result)) const costs_gap *costs_gaps_named(const costs_gaps *gaps, core_str_t key);

#endif
