#ifndef SYSTEMS_TRADE_MIX_MIX_ATTEND_MIX_ATTEND_SHEETS_H
#define SYSTEMS_TRADE_MIX_MIX_ATTEND_MIX_ATTEND_SHEETS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"
#include "systems/trade/mix/mix_attend/mix_attend.h"

enum { MIX_ATTEND_SHEET_PRICES = 256, MIX_ATTEND_SHEET_TICKETS = 40 };

typedef struct mix_attend_door_sums {
    int64_t income_cents;
    int64_t discount_cents;
    int64_t above_cents;
    int64_t other_lines_cents;
    int64_t rest_cents;
    int64_t rest_milli;
    int64_t bar_cents;
    int64_t bar_milli;
    int64_t till_cents;
    int64_t till_milli;
    uint32_t receipts_with_lines;
    uint32_t rest_lines;
    uint32_t entry_lines;
    uint32_t lines_gone;
    uint32_t paid_only;
    uint32_t night_receipts;
    mix_attend_sums visitors;
} mix_attend_door_sums;

typedef struct mix_attend_door_scratch {
    mix_attend_price prices[MIX_ATTEND_SHEET_PRICES];
    mix_attend_door_sums sums;
    mix_scheme_pick pick;
    uint32_t price_count;
    uint32_t reserved;
    uint8_t entry[MIX_SALES_ITEMS + 1];
} mix_attend_door_scratch;

typedef struct mix_attend_door_read {
    const mix_sales_book *book;
    const mix_attend_book *entries;
    const mix_scheme_book *schemes;
    const mix_free_book *free_book;
    mix_attend_door_scratch *scratch;
    int64_t door_cents;
    int32_t night;
    bool open;
    bool money_unknown;
    uint8_t reserved[2];
} mix_attend_door_read;

extern const rows_table mix_attend_door_table;

__attribute__((warn_unused_result)) bool mix_attend_door_collect(const mix_attend_door_read *read, unsigned char *place, uint32_t capacity, uint32_t *bytes);

#endif
